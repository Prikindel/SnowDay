#pragma once
#include <windows.h>
#include <shlobj.h>
#include <string>

namespace snow {
// Only replace or remove a shortcut when it belongs to this executable.
struct StartupShortcut {
    std::wstring exe, dir, link;
    enum class Auto { disabled, enabled, conflict };
    Auto startup() const {
        if (link.empty()) return Auto::conflict;
        if (GetFileAttributesW(link.c_str())==INVALID_FILE_ATTRIBUTES)
            return GetLastError()==ERROR_FILE_NOT_FOUND ? Auto::disabled : Auto::conflict;
        IShellLinkW* shell=nullptr;
        IPersistFile* file=nullptr;
        bool ours=false;
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&shell)))) {
            if (SUCCEEDED(shell->QueryInterface(IID_PPV_ARGS(&file)))) {
                wchar_t target[32768]{}, args[128]{};
                ours=SUCCEEDED(file->Load(link.c_str(),STGM_READ)) &&
                     SUCCEEDED(shell->GetPath(target,32768,nullptr,SLGP_RAWPATH)) &&
                     _wcsicmp(target,exe.c_str())==0 &&
                     SUCCEEDED(shell->GetArguments(args,128)) && wcscmp(args,L"--startup")==0;
                file->Release();
            }
            shell->Release();
        }
        return ours ? Auto::enabled : Auto::conflict;
    }
    bool setStartup(bool want,const wchar_t* description=L"SnowDay · Новогоднее поздравление") const {
        Auto before=startup();
        if (before==Auto::conflict) return false;
        if ((before==Auto::enabled)==want) return true;
        if (!want) return DeleteFileW(link.c_str())!=FALSE;
        IShellLinkW* shell=nullptr;
        IPersistFile* file=nullptr;
        bool ok=false;
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&shell)))) {
            if (SUCCEEDED(shell->QueryInterface(IID_PPV_ARGS(&file)))) {
                ok=SUCCEEDED(shell->SetPath(exe.c_str())) && SUCCEEDED(shell->SetArguments(L"--startup")) &&
                   SUCCEEDED(shell->SetWorkingDirectory(dir.c_str())) &&
                   SUCCEEDED(shell->SetDescription(description)) &&
                   SUCCEEDED(file->Save(link.c_str(),TRUE));
                file->Release();
            }
            shell->Release();
        }
        return ok;
    }
};
}
