#include <windows.h>
#include <iostream>

typedef enum _SYSTEM_INFORMATION_CLASS { SystemMemoryListInformation = 80 } SYSTEM_INFORMATION_CLASS;
typedef enum _POOL_MODIFIED_TYPE { StandbyModified = 2 } POOL_MODIFIED_TYPE;

extern "C" __declspec(dllimport) NTSTATUS NTAPI NtSetSystemInformation(
    SYSTEM_INFORMATION_CLASS SystemInformationClass,
    PVOID SystemInformation,
    ULONG SystemInformationLength
);

NTSTATUS ClearSystemCache() {
    POOL_MODIFIED_TYPE memoryType = StandbyModified;
    return NtSetSystemInformation(
        SystemMemoryListInformation,
        &memoryType,
        sizeof(memoryType)
    );
}

SERVICE_STATUS_HANDLE g_ServiceStatusHandle = NULL;
SERVICE_STATUS g_ServiceStatus = { 0 };
HANDLE g_ServiceStopEvent = INVALID_HANDLE_VALUE;

const WCHAR* SERVICE_NAME = L"NarkowaCashSvc";

VOID WINAPI ServiceMain(DWORD argc, LPWSTR* argv);
VOID WINAPI ServiceCtrlHandler(DWORD CtrlCode);
DWORD WINAPI ServiceWorkerThread(LPVOID lpParam);


int main(int argc, char* argv[]) {
    if (argc > 1) {
        if (_stricmp(argv[1], "install") == 0) {
            SC_HANDLE hSCManager = OpenSCManager(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
            if (hSCManager == NULL) {
                return 1;
            }

            char path[MAX_PATH];
            GetModuleFileNameA(NULL, path, MAX_PATH);

            SC_HANDLE hService = CreateServiceA(
                hSCManager,
                "NarkowaCashSvc",
                "NarkowaCash Service",
                SERVICE_ALL_ACCESS,
                SERVICE_WIN32_OWN_PROCESS,
                SERVICE_AUTO_START,
                SERVICE_ERROR_NORMAL,
                path,
                NULL, NULL, NULL, NULL, NULL);

            if (hService == NULL) {
                CloseServiceHandle(hSCManager);
                return 1;
            }

            CloseServiceHandle(hService);
            CloseServiceHandle(hSCManager);
            return 0;
        }
        else if (_stricmp(argv[1], "uninstall") == 0) {
            SC_HANDLE hSCManager = OpenSCManager(NULL, NULL, SC_MANAGER_ALL_ACCESS);
            if (hSCManager == NULL) {
                return 1;
            }
            SC_HANDLE hService = OpenServiceA(hSCManager, "NarkowaCashSvc", DELETE);
            if (hService == NULL) {
                CloseServiceHandle(hSCManager);
                return 1;
            }
            DeleteService(hService);
            CloseServiceHandle(hService);
            CloseServiceHandle(hSCManager);
            return 0;
        }
    }

    SERVICE_TABLE_ENTRYW ServiceTable[] = {
        {(LPWSTR)SERVICE_NAME, (LPSERVICE_MAIN_FUNCTIONW)ServiceMain},
        {NULL, NULL}
    };

    if (StartServiceCtrlDispatcherW(ServiceTable) == FALSE) {
        return GetLastError();
    }

    return 0;
}


VOID WINAPI ServiceMain(DWORD argc, LPWSTR* argv) {
    g_ServiceStatusHandle = RegisterServiceCtrlHandlerW(SERVICE_NAME, ServiceCtrlHandler);
    if (g_ServiceStatusHandle == NULL) return;

    g_ServiceStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_ServiceStatus.dwServiceSpecificExitCode = 0;
    
    g_ServiceStatus.dwControlsAccepted = 0;
    g_ServiceStatus.dwCurrentState = SERVICE_START_PENDING;
    g_ServiceStatus.dwWin32ExitCode = 0;
    g_ServiceStatus.dwCheckPoint = 0;
    SetServiceStatus(g_ServiceStatusHandle, &g_ServiceStatus);

    g_ServiceStopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (g_ServiceStopEvent == NULL) {
        g_ServiceStatus.dwCurrentState = SERVICE_STOPPED;
        SetServiceStatus(g_ServiceStatusHandle, &g_ServiceStatus);
        return;
    }

    g_ServiceStatus.dwControlsAccepted = SERVICE_ACCEPT_STOP;
    g_ServiceStatus.dwCurrentState = SERVICE_RUNNING;
    SetServiceStatus(g_ServiceStatusHandle, &g_ServiceStatus);

    HANDLE hThread = CreateThread(NULL, 0, ServiceWorkerThread, NULL, 0, NULL);
    WaitForSingleObject(g_ServiceStopEvent, INFINITE);

    g_ServiceStatus.dwCurrentState = SERVICE_STOPPED;
    SetServiceStatus(g_ServiceStatusHandle, &g_ServiceStatus);
    CloseHandle(g_ServiceStopEvent);
}

VOID WINAPI ServiceCtrlHandler(DWORD CtrlCode) {
    switch (CtrlCode) {
    case SERVICE_CONTROL_STOP:
        if (g_ServiceStatus.dwCurrentState == SERVICE_RUNNING) {
            SetEvent(g_ServiceStopEvent);
        }
        break;
    default:
        break;
    }
}

DWORD WINAPI ServiceWorkerThread(LPVOID lpParam) {
    HANDLE hPipe = INVALID_HANDLE_VALUE;
    const WCHAR* pipeName = L"\\\\.\\pipe\\NarkowaCashPipe";

    while (WaitForSingleObject(g_ServiceStopEvent, 0) != WAIT_OBJECT_0) {
        hPipe = CreateNamedPipeW(
            pipeName, PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            1, 1024, 1024, 0, NULL);

        if (hPipe == INVALID_HANDLE_VALUE) {
            Sleep(5000);
            continue;
        }

        if (ConnectNamedPipe(hPipe, NULL) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED)) {
            char buffer[16];
            DWORD bytesRead = 0;
            
            if (ReadFile(hPipe, buffer, sizeof(buffer), &bytesRead, NULL) && bytesRead > 0) {
                if (strncmp(buffer, "CLEAN", 5) == 0) {
                    NTSTATUS status = ClearSystemCache();
                    const char* response = (status == 0) ? "OK" : "FAIL";
                    DWORD bytesWritten = 0;
                    WriteFile(hPipe, response, strlen(response), &bytesWritten, NULL);
                }
                else if (strncmp(buffer, "SHUTDOWN", 8) == 0) {
                    const char* response = "STOPPING";
                    DWORD bytesWritten = 0;
                    WriteFile(hPipe, response, strlen(response), &bytesWritten, NULL);
                    SetEvent(g_ServiceStopEvent);
                }
            }
        }
        
        DisconnectNamedPipe(hPipe);
        CloseHandle(hPipe);
    }

    return 0;
}

