// Sandgram Test: Wine has no WcsCreateIccProfile, so there are no color
// profiles at all and the client takes the usual sRGB.
#include <windows.h>
__declspec(dllexport) HANDLE WINAPI OpenColorProfileW(void *p, DWORD a, DWORD s, DWORD c) { SetLastError(ERROR_NOT_SUPPORTED); return NULL; }
__declspec(dllexport) HANDLE WINAPI WcsCreateIccProfile(HANDLE p, DWORD o) { SetLastError(ERROR_NOT_SUPPORTED); return NULL; }
__declspec(dllexport) BOOL WINAPI GetColorProfileFromHandle(HANDLE p, BYTE *b, DWORD *n) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
__declspec(dllexport) BOOL WINAPI CloseColorProfile(HANDLE p) { return TRUE; }
BOOL WINAPI DllMain(HINSTANCE i, DWORD r, void *x) { return TRUE; }
