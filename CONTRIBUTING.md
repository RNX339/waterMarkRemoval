# Contributing

## Reporting a problem

Please include:

- Windows version and build number
- x86 or x64 architecture
- GCC version
- Full build output
- Whether `explorer.exe` was restarted
- Whether Defender or another endpoint-security product blocked the operation

## Development

Keep changes focused. In particular:

- Preserve existing behavior for text that does not match watermark patterns.
- Do not add license activation, credential theft, persistence, or covert
  remote-control functionality.
- Use clear names and avoid unrelated formatting changes.
- Test a normal build before submitting changes.

## Pull requests

Before submitting:

1. Build `watermark_hook.dll`.
2. Build `inject.exe`.
3. Verify the injector reports the correct Explorer PID.
4. Test cleanup by restarting Explorer.
