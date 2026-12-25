# Adds a 40 GB page file on D: without a reboot.
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class PageFile {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
  struct UNICODE_STRING { public ushort Length; public ushort MaximumLength; [MarshalAs(UnmanagedType.LPWStr)] public string Buffer; }
  [StructLayout(LayoutKind.Sequential, Pack = 4)]
  struct TOKEN_PRIVILEGES { public int Count; public long Luid; public int Attributes; }
  [DllImport("ntdll.dll")] static extern int NtCreatePagingFile(ref UNICODE_STRING name, ref long min, ref long max, uint flags);
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern uint QueryDosDevice(string name, System.Text.StringBuilder path, int max);
  [DllImport("kernel32.dll")] static extern IntPtr GetCurrentProcess();
  [DllImport("advapi32.dll", SetLastError = true)] static extern bool OpenProcessToken(IntPtr process, int access, out IntPtr token);
  [DllImport("advapi32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool LookupPrivilegeValue(string host, string name, out long luid);
  [DllImport("advapi32.dll", SetLastError = true)] static extern bool AdjustTokenPrivileges(IntPtr token, bool off, ref TOKEN_PRIVILEGES to, int size, IntPtr was, IntPtr length);
  public static string Add(string drive, long bytes) {
    IntPtr token; long luid;
    if (!OpenProcessToken(GetCurrentProcess(), 0x28, out token)) return "token " + Marshal.GetLastWin32Error();
    if (!LookupPrivilegeValue(null, "SeCreatePagefilePrivilege", out luid)) return "luid " + Marshal.GetLastWin32Error();
    var tp = new TOKEN_PRIVILEGES { Count = 1, Luid = luid, Attributes = 2 };
    AdjustTokenPrivileges(token, false, ref tp, 0, IntPtr.Zero, IntPtr.Zero);
    int privilege = Marshal.GetLastWin32Error();
    var device = new System.Text.StringBuilder(260);
    if (QueryDosDevice(drive, device, 260) == 0) return "device " + Marshal.GetLastWin32Error();
    string path = device.ToString() + "\\sandpage.sys";
    var name = new UNICODE_STRING { Length = (ushort)(path.Length * 2), MaximumLength = (ushort)(path.Length * 2 + 2), Buffer = path };
    long size = bytes, max = bytes;
    int status = NtCreatePagingFile(ref name, ref size, ref max, 0);
    return "privilege " + privilege + ", status 0x" + status.ToString("X8") + " for " + path;
  }
}
'@
function Show { $os = Get-CimInstance Win32_OperatingSystem; '{0:N1} GB of memory allowed' -f ($os.TotalVirtualMemorySize / 1MB) }
Show
[PageFile]::Add('D:', 40GB)
Show
exit 0
