# StdUtils Windows tests

These native tests exercise the current upstream implementation after the follow-up changes.

- `ParameterParserOwnership.vcxproj` builds ANSI and Unicode parser harnesses. It supplies mocked CRT accessor/startup functions and tests per-call snapshot reuse, failure output isolation, invalid result shapes, parser semantics, concurrency during first initialization, and raw destination/index boundaries. It does not use parser cache internals.
- The ownership harness accepts isolated modes `snapshot`, `invalid-argc`, `public-failure`, `legacy-result`, `public-negative-argc`, `raw-index`, and `raw-buffer`. They are used for baseline/candidate controls and isolated mutation runs; each mode returns zero only when its expected invariant holds.
  The public-failure/negative-argc modes classify malformed CRT-state effects separately from supported installer inputs; `legacy-result` preserves legacy CRT return-value compatibility.
  Select a mode by setting `STDUTILS_TEST_CASE` in the child process environment; this avoids relying on the host CRT argument vector that the fixture replaces.
- `ParameterParserRuntime.vcxproj` loads a real ANSI or Unicode `StdUtils.dll`, calls `ParameterCnt` 1,000 times per load through the plugin ABI, explicitly unloads the DLL, confirms it was unmapped, and runs 25 cycles. It checks that the CRT argv table remains valid and stable within and across reloads when the process CRT retains its initialized globals. NSIS output stack nodes are released with `GlobalFree`, matching the plugin API allocation contract.
- `ProcessTerminationCleanup.vcxproj` probes process termination and explicit FreeLibrary cleanup using a timer and MessageBox marker. Process termination must exit without the marker; explicit FreeLibrary must produce it.
- `ParameterParserRegression.nsi` checks documented GetParameter/TestParameter defaults, presence, empty values, first duplicate, equals handling, quoted whitespace, count, empty raw tokens, and ParameterStr bounds. It writes a PASS marker only after all assertions succeed. Compile it with the matching plugin in `Plugins/Release_Unicode`, then run it with `/S /empty= /flag /dup=first --dup=second --eq=a=b "/spaced=left side" ""`.

Build the native ownership harness from the repository root:

```powershell
$vs = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio'
$msbuild = Join-Path $vs (Join-Path '2022' 'BuildTools\MSBuild\Current\Bin\MSBuild.exe')
& $msbuild Tests\StdUtils\ParameterParserOwnership.vcxproj /m /t:Build /p:Configuration=Release_Unicode /p:Platform=Win32 /p:PlatformToolset=v141 /p:WindowsTargetPlatformVersion=10.0.20348.0
& "$env:LOCALAPPDATA\StdUtils-ParameterParserOwnership\Release_Unicode\ParameterParserOwnership.exe"
& $msbuild Tests\StdUtils\ParameterParserOwnership.vcxproj /m /t:Build /p:Configuration=Release_ANSI /p:Platform=Win32 /p:PlatformToolset=v141 /p:WindowsTargetPlatformVersion=10.0.20348.0
& "$env:LOCALAPPDATA\StdUtils-ParameterParserOwnership\Release_ANSI\ParameterParserOwnership.exe"
```

The native runtime host takes a full path to a matching plugin DLL followed by at least one installer argument. It is component-level ABI evidence, not a replacement for NSIS script integration. Tiny is Unicode-only and should be tested only against behavior it exports.

Build and run result logs belong outside the source contribution. NSIS 3.13 on the verified workstation is Unicode; ANSI NSIS installer integration requires a compatible ANSI host.
