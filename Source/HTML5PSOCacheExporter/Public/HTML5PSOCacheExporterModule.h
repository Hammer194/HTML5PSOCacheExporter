// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

#ifndef PLATFORM_HTML5
#if defined(__EMSCRIPTEN__)
#define PLATFORM_HTML5 1
#else
#define PLATFORM_HTML5 0
#endif
#endif

class FHTML5PSOCacheExporterModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

#if PLATFORM_HTML5 && !UE_BUILD_SHIPPING
	/** Flushes bound PSOs to disk and triggers browser downloads for all files in Saved/CollectedPSOs. */
	static void ExportCollectedPSOs();
#endif
};