// Copyright Epic Games, Inc. All Rights Reserved.

#include "HTML5PSOCacheExporterModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogHTML5PSOCacheExporter, Log, All);

#if PLATFORM_HTML5 && !UE_BUILD_SHIPPING

#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PipelineFileCache.h"
#include <emscripten/emscripten.h>

// Forward declaration for the C-linkage entry point called from JavaScript
extern "C" void EMSCRIPTEN_KEEPALIVE UE_TriggerPSOCacheExport();

// Creates a floating button over the HTML5 canvas and binds it to the C++ export callback
EM_JS(void, JS_CreatePSOExportButton, (), {
	if (typeof document === 'undefined') {
		return;
	}

	if (document.getElementById('ue-pso-export-btn')) {
		return;
	}

	const btn = document.createElement('button');
	btn.id = 'ue-pso-export-btn';
	btn.textContent = 'Download PSOs';
	btn.style.position = 'fixed';
	btn.style.right = '16px';
	btn.style.bottom = '16px';
	btn.style.zIndex = '99999';
	btn.style.padding = '8px 14px';
	btn.style.backgroundColor = '#1f6feb';
	btn.style.color = '#ffffff';
	btn.style.border = '1px solid rgba(255, 255, 255, 0.25)';
	btn.style.borderRadius = '6px';
	btn.style.fontFamily = 'sans-serif';
	btn.style.fontSize = '13px';
	btn.style.fontWeight = '600';
	btn.style.cursor = 'pointer';
	btn.style.boxShadow = '0 2px 8px rgba(0, 0, 0, 0.35)';

	btn.onmouseenter = function() {
		btn.style.backgroundColor = '#388bfd';
	};
	btn.onmouseleave = function() {
		btn.style.backgroundColor = '#1f6feb';
	};
	btn.onclick = function() {
		if (typeof _UE_TriggerPSOCacheExport === 'function') {
			_UE_TriggerPSOCacheExport();
		} else if (typeof Module !== 'undefined' && typeof Module._UE_TriggerPSOCacheExport === 'function') {
			Module._UE_TriggerPSOCacheExport();
		} else {
			console.error('[HTML5PSOCacheExporter] _UE_TriggerPSOCacheExport symbol not found.');
		}
	};

	document.body.appendChild(btn);
});

// Removes the floating button when the module shuts down
EM_JS(void, JS_RemovePSOExportButton, (), {
	if (typeof document === 'undefined') {
		return;
	}
	const btn = document.getElementById('ue-pso-export-btn');
	if (btn && btn.parentNode) {
		btn.parentNode.removeChild(btn);
	}
});

// Downloads a raw byte buffer from Wasm linear memory.
// Both DataPtr (const uint8*) and DataSize (size_t) become JS BigInt under -sMEMORY64=1
// and JS Number under wasm32, keeping (DataPtr + DataSize) type-consistent in both modes.
void JS_DownloadBinaryFile_BrowserMainThread(const char* FileNameUTF8, const uint8* DataPtr, size_t DataSize)
{
	MAIN_THREAD_EM_ASM({
		var fileNamePtr = $0;
		var dataPtr = Number($1);
		var dataSize = Number($2);

		if (typeof document === 'undefined' || !dataPtr || !dataSize) {
			return;
		}

		// Compute the end address in the native pointer type (BigInt under MEMORY64, Number under wasm32),
		// then convert both indices to Number for Uint8Array.prototype.subarray.
		var fileName = UTF8ToString(Number(fileNamePtr));

		var start = dataPtr;
		var end = dataPtr + dataSize;
		var view = HEAPU8.subarray(start, end);
		var copy = new Uint8Array(view);

		var blob = new Blob([copy], { type: 'application/octet-stream' });
		var url = URL.createObjectURL(blob);

		var link = document.createElement('a');
		link.href = url;
		link.download = fileName;
		link.style.display = 'none';
		document.body.appendChild(link);
		link.click();
		document.body.removeChild(link);

		setTimeout(function() {
			URL.revokeObjectURL(url);
		}, 2000);
	}, FileNameUTF8, DataPtr, DataSize);
}

// Shows a brief toast/alert notification in the browser
EM_JS(void, JS_NotifyUser, (const char* MessageUTF8), {
	const msg = UTF8ToString(MessageUTF8);
	console.log('[HTML5PSOCacheExporter]', msg);
	if (typeof alert !== 'undefined') {
		alert(msg);
	}
});

extern "C" void EMSCRIPTEN_KEEPALIVE UE_TriggerPSOCacheExport()
{
	// Marshal execution onto the Game Thread to safely access FPipelineFileCacheManager and IFileManager
	AsyncTask(ENamedThreads::GameThread, []()
	{
		FHTML5PSOCacheExporterModule::ExportCollectedPSOs();
	});
}

void FHTML5PSOCacheExporterModule::ExportCollectedPSOs()
{
	// 1. Flush currently recorded bound PSOs from memory to disk
	const bool bSaved = FPipelineFileCacheManager::SavePipelineFileCache(FPipelineFileCacheManager::SaveMode::BoundPSOsOnly);
	UE_LOG(LogHTML5PSOCacheExporter, Log, TEXT("SavePipelineFileCache(BoundPSOsOnly) returned: %s"), bSaved ? TEXT("true") : TEXT("false"));

	// 2. Locate Saved/CollectedPSOs in the virtual filesystem
	const FString CollectedPSODir = FPaths::ProjectSavedDir() / TEXT("CollectedPSOs");
	const FString SearchPattern = CollectedPSODir / TEXT("*.*");

	TArray<FString> FoundFiles;
	IFileManager::Get().FindFiles(FoundFiles, *SearchPattern, /*bFiles=*/true, /*bDirectories=*/false);

	if (FoundFiles.Num() == 0)
	{
		UE_LOG(LogHTML5PSOCacheExporter, Warning, TEXT("No PSO files found in: %s"), *CollectedPSODir);
		JS_NotifyUser("No recorded PSO files found in Saved/CollectedPSOs. Make sure r.ShaderPipelineCache.LogPSO=1 is enabled.");
		return;
	}

	// 3. Read each file into memory and trigger a browser download
	int32 ExportedCount = 0;
	for (const FString& FileName : FoundFiles)
	{
		// Skip temporary journal files if any exist
		if (FileName.EndsWith(TEXT(".jnl")) || FileName.EndsWith(TEXT(".tmp")))
		{
			continue;
		}

		const FString FullPath = CollectedPSODir / FileName;
		TArray<uint8> FileBytes;
		if (FFileHelper::LoadFileToArray(FileBytes, *FullPath) && FileBytes.Num() > 0)
		{
			UE_LOG(LogHTML5PSOCacheExporter, Log, TEXT("Downloading PSO cache file: %s (%d bytes)"), *FileName, FileBytes.Num());
			FTCHARToUTF8 UTF8FileName(*FileName);
			JS_DownloadBinaryFile_BrowserMainThread(UTF8FileName.Get(), FileBytes.GetData(), static_cast<size_t>(FileBytes.Num()));
			ExportedCount++;
		}
		else
		{
			UE_LOG(LogHTML5PSOCacheExporter, Warning, TEXT("Skipped empty or unreadable file: %s"), *FullPath);
		}
	}

	if (ExportedCount == 0)
	{
		JS_NotifyUser("Found files in Saved/CollectedPSOs, but all were empty or unreadable.");
	}
}

#endif // PLATFORM_HTML5 && !UE_BUILD_SHIPPING

void FHTML5PSOCacheExporterModule::StartupModule()
{
#if PLATFORM_HTML5 && !UE_BUILD_SHIPPING
#if defined(__EMSCRIPTEN_PTHREADS__)
	// Inject the floating button on the browser main thread
	emscripten_async_run_in_main_runtime_thread(EM_FUNC_SIG_V, reinterpret_cast<void*>(&JS_CreatePSOExportButton));
#else
	JS_CreatePSOExportButton();
#endif
#endif
}

void FHTML5PSOCacheExporterModule::ShutdownModule()
{
#if PLATFORM_HTML5 && !UE_BUILD_SHIPPING
#if defined(__EMSCRIPTEN_PTHREADS__)
	emscripten_async_run_in_main_runtime_thread(EM_FUNC_SIG_V, reinterpret_cast<void*>(&JS_RemovePSOExportButton));
#else
	JS_RemovePSOExportButton();
#endif
#endif
}

IMPLEMENT_MODULE(FHTML5PSOCacheExporterModule, HTML5PSOCacheExporter)