# HTML5PSOCacheExporter

A lightweight Unreal Engine 5.3 plugin for HTML5 / WebAssembly builds aimed at helping reduce PSO hitches on **WebGPU RHI** by flushing recorded bound PSOs and downloading `.rec.upipelinecache` files from `Saved/CollectedPSOs` via a floating browser button.

* **Architecture Support**: `wasm64` (`-sMEMORY64=1`) has been tested; `wasm32` has not been tested.
* **Shipping Builds**: Excluded/stripped in `Shipping` builds (`!UE_BUILD_SHIPPING`), so Shipping packages are unaffected.

## Installation

Copy the `HTML5PSOCacheExporter` folder into your project's `Plugins/` directory (for example, `<YourProject>/Plugins/HTML5PSOCacheExporter/`) and enable it in your project.

## Configuration

Add the following console variables to your project's `.ini` configuration (such as `Config/DefaultEngine.ini` or your HTML5 platform `.ini`):

```ini
[ConsoleVariables]
r.ShaderPipelineCache.Enabled=1
r.ShaderPipelineCache.SaveBoundPSOLog=1
```

## Usage Workflow

1. Package your Unreal Engine 5.3 project for HTML5 in a non-Shipping build with PSO logging enabled.
2. Run the build in your browser and visit scenes, camera views, and effects so shaders/pipelines are bound.
3. Click the floating **Download PSOs** button on the page to flush and download the `.rec.upipelinecache` file(s) before closing or refreshing the tab.

For downstream PSO cache building and packaging steps, see the Unreal Engine 5.3 [documentation](https://dev.epicgames.com/documentation/unreal-engine/manually-creating-bundled-pso-caches-in-unreal-engine?application_version=5.3)

## License

This project is licensed under the [MIT License](LICENSE).