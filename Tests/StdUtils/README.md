# StdUtils Windows tests

These native tests are being adapted to upstream `3bc59df`. They are not yet part of upstream and must be built and run before the follow-up is considered verified.

- `ParameterParserOwnership.vcxproj` builds ANSI and Unicode parser harnesses. It supplies mocked CRT accessor/startup functions and tests per-call snapshot reuse, failure output isolation, parser semantics and raw destination/index boundaries. It does not use parser cache internals.
- `ParameterParserRuntime.vcxproj` loads a real ANSI or Unicode `StdUtils.dll`, calls `ParameterCnt` through the plugin ABI, explicitly unloads the DLL, confirms it was unmapped, and runs 25 cycles. The CRT argv table should remain valid and stable across plugin reloads when the process CRT retains its initialized globals. NSIS output stack nodes are released with `GlobalFree`, matching the plugin API allocation contract.
- `ProcessTerminationCleanup.vcxproj` probes process termination and explicit FreeLibrary cleanup using a timer and MessageBox marker. A proposed DllMain process-termination guard should produce no marker on process exit while explicit FreeLibrary still runs cleanup. Run this fixture only after applying that source change.

Build commands for the unit fixture (run from repository root):

```powershell
$msbuild = 'C:\Program Files (x86)\Microsoft Visual Studio2\BuildTools\MSBuild\Current\Bin\MSBuild.exe'
& $msbuild Tests\StdUtils\ParameterParserOwnership.vcxproj /m /t:Build /p:Configuration=Release_Unicode /p:Platform=Win32 /p:PlatformToolset=v141 /p:WindowsTargetPlatformVersion=10.0.20348.0
& $msbuild Tests\StdUtils\ParameterParserOwnership.vcxproj /m /t:Build /p:Configuration=Release_ANSI /p:Platform=Win32 /p:PlatformToolset=v141 /p:WindowsTargetPlatformVersion=10.0.20348.0
```

The real runtime host takes a full path to a matching plugin DLL followed by at least one installer argument. It is component-level ABI evidence, not a replacement for NSIS script integration. Tiny is Unicode-only and should be tested only against behavior it exports.
