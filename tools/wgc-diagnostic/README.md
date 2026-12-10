# Windows Graphics Capture diagnostic

This is an isolated, opt-in WGC smoke test. It creates a visible synthetic
window, opens a WGC session for that window, and checks whether a frame with
valid dimensions and a surface arrives. It does not record, transmit or
inspect pixel contents, capture other windows, change display affinity,
or modify the VNC server. It retains the normal Windows capture indication.

## Build and run

Use an MSVC developer command prompt with a recent Windows SDK providing
the C++/WinRT projection headers (Windows SDK 10.0.22621 or later recommended):

```powershell
cmake -S tools/wgc-diagnostic -B build/wgc-diagnostic -A x64
cmake --build build/wgc-diagnostic --config Release
.\build\wgc-diagnostic\Release\wgc-diagnostic.exe
```

Run interactively on the Windows machine, not in Session 0. Exit code 0
means a valid surface arrived; other codes indicate unsupported WGC,
initialization failure, invalid geometry or a timeout. This is not a test
of Veyon interoperability, display affinity, desktop duplication, or
protected-content behavior.

## Repository investigation

The current capture implementation is represented by ScreenCapture and
DeskDupEngine in winvnc/winvnc. DeskDupEngine is a wrapper around a separate
DLL and consumes shared framebuffer and change-buffer mappings. The
diagnostic is deliberately built outside the existing winvnc target,
so that neither the existing capture behavior nor build dependencies are
changed. Production evaluation of a new backend would require explicit
administrator configuration, operator-visible capture policy, integration
and regression testing.

Microsoft references:

- https://learn.microsoft.com/windows/win32/api/windows.graphics.capture.interop/nf-windows-graphics-capture-interop-igraphicscaptureiteminterop-createforwindow
- https://learn.microsoft.com/windows/win32/api/windows.graphics.directx.direct3d11.interop/nf-windows-graphics-directx-direct3d11-interop-createdirect3d11devicefromdxgidevice
- https://learn.microsoft.com/uwp/api/windows.graphics.capture.direct3d11captureframepool.createfreethreaded
