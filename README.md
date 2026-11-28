# Windows Watermark Hook

A Windows C proof-of-concept that demonstrates intercepting GDI and GDI+ text
drawing calls in `explorer.exe` to suppress known Windows evaluation and Insider
Preview watermark strings.

> [!WARNING]
> This project injects code into `explorer.exe`, modifies process behavior at
> runtime, and is intended for isolated testing only. It is not an official
> Microsoft tool and is not needed to activate or legally license Windows.
> Use of the project may trigger endpoint security controls or violate a
> system's acceptable-use policy. Restore Explorer normally when finished and
> test only on systems you own or are authorized to administer.

## How it works

`inject.exe` locates `explorer.exe` and uses the Windows API to load
`watermark_hook.dll` into that process.

The DLL initializes MinHook and replaces selected text-rendering entry points:

- `gdi32.dll!ExtTextOutW`
- `gdi32.dll!TextOutW`
- `user32.dll!DrawTextW`
- `user32.dll!DrawTextExW`
- GDI+ `GdipDrawString` and `GdipDrawDriverString`, when available

Calls containing known watermark phrases are skipped and reported through
`OutputDebugStringW`. Other text calls continue to the original functions.

The batch script restarts Explorer, builds both executables, restarts Explorer
again, and injects the DLL. Explorer is restarted as part of this workflow.

## Requirements

- Windows x64
- MinGW-w64 GCC
- The `explorer.exe` target and DLL must use compatible architectures
- A local copy of [MinHook](https://github.com/TsudaKageyu/minhook)
- Administrator privileges may be required depending on Windows, Defender,
  and process-policy settings

The repository is currently designed around x64. The included MinHook sources
must remain below the `minhook\` directory.

## Build

Open an x64 MinGW-w64 terminal in the project directory and run:

```bat
rebuild_and_inject.bat
```

The script builds:

- `watermark_hook.dll`
- `inject.exe`

It also kills and restarts `Explorer.exe`.

To rebuild only the DLL:

```bat
gcc -shared watermark_hook.c ^
    minhook\src\buffer.c ^
    minhook\src\hook.c ^
    minhook\src\trampoline.c ^
    minhook\src\hde\hde64.c ^
    -Iminhook\include ^
    -o watermark_hook.dll ^
    -luser32
```

To rebuild only the injector:

```bat
gcc inject.c -o inject.exe -municode
```

## Run

From an x64 MinGW-w64 terminal:

```bat
inject.exe "%CD%\watermark_hook.dll"
```

For automatic build and injection:

```bat
rebuild_and_inject.bat
```

After injection, Explorer remains modified only until it is restarted. Restarting
Explorer unloads the DLL. Antivirus or application-control software may block
process injection or DLL loading.

## Debugging

The hook writes messages through `OutputDebugStringW`, for example:

```text
[WM] hooks active, watermark suppression enabled
[WM] SUPPRESSED via DrawTextW: "Evaluation copy..."
```

Use Sysinternals DebugView or another debugger with Win32 debug-output capture
enabled.

## Project layout

```text
inject.c               Finds explorer.exe and loads the DLL.
watermark_hook.c       Hook definitions and watermark matching.
rebuild_and_inject.bat Builds both outputs and performs the injection.
minhook/               MinHook dependency sources and headers.
```

## Limitations

- Windows and Explorer updates can change rendering APIs or add new text paths.
- Matching is text-based and limited to the strings in `looks_like_watermark`.
- Debug builds and binaries are architecture and compiler dependent.
- Existing Explorer instances and elevated processes may need different handling.
- The project does not bypass Windows activation or licensing.

## Cleanup

Restart Explorer with:

```bat
taskkill /f /im explorer.exe
start explorer.exe
```

This unloads the hook from Explorer.

## Third-party dependency

This project uses [MinHook](https://github.com/TsudaKageyu/minhook). Its source
and license are in `minhook/`. Consult that directory and its license before
redistributing a binary.

## Contributing

Issues should include Windows build number, architecture, GCC version, and
whether the DLL was loaded successfully. Do not upload unrelated personal data
or activation/license information.
