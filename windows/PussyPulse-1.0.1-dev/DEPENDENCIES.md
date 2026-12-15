# Dependencies and provenance

PussyPulse 1.0.1-dev derives from koogar/HardwareSerialMonitor, GPL-2.0.
Source mirror: https://github.com/Len-china/HardwareSerialMonitor
Original snapshot: 5560f0b0ddcb27db3aae6420b3d6247697e48e63.
Complete used client sources, offline tests and build helper accompany source.zip.

Runtime: installed .NET Framework 4.8 and Windows system APIs (WinForms, Registry,
serial ports, PDH, Configuration Manager, DXGI). Those OS components are not bundled.
No Python is required to run the application. No installer framework, external
sensor DLL, kernel driver or private firmware history is redistributed.

Optional legacy sensor support remains opt-in and hash-pinned, but the optional binary
and its matching-source/license/driver obligations are not cleared for this package.
No blanket firmware license or public firmware distribution permission is asserted.

Primary API references:
- https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhgetformattedcounterarrayw
- https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhaddenglishcountera
- https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiadapter1-getdesc1
- https://learn.microsoft.com/en-us/windows/win32/api/dxgi/ns-dxgi-dxgi_adapter_desc1
