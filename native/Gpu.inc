#ifdef _WIN32
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>
#include <tlhelp32.h>
#pragma comment(lib, "pdh.lib")
#endif
// Sample the busiest GPU engine of this process, never the whole desktop.
struct StudioEngineMeter {
#ifdef _WIN32
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;
    StudioEngineMeter() {
        if (PdhOpenQueryW(nullptr,0,&query) == ERROR_SUCCESS &&
            PdhAddEnglishCounterW(query,L"\\GPU Engine(*)\\Utilization Percentage",0,&counter) == ERROR_SUCCESS)
            PdhCollectQueryData(query);
    }
    ~StudioEngineMeter() { if (query) PdhCloseQuery(query); }
#endif
    QString read() const {
#ifdef _WIN32
        if (counter && PdhCollectQueryData(query)==ERROR_SUCCESS) {
            DWORD bytes=0, count=0;
            if (PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&count,nullptr)==PDH_MORE_DATA && bytes<16777216) {
                std::vector<unsigned char> data(bytes);
                auto *items=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(data.data());
                if (PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&count,items)==ERROR_SUCCESS) {
                    const QString prefix=QStringLiteral("pid_%1_").arg(GetCurrentProcessId());
                    double peak=-1;
                    for (DWORD i=0;i<count;++i) {
                        const auto &v=items[i].FmtValue;
                        if ((v.CStatus==PDH_CSTATUS_VALID_DATA || v.CStatus==PDH_CSTATUS_NEW_DATA) &&
                            QString::fromWCharArray(items[i].szName).startsWith(prefix))
                            peak=qMax(peak,v.doubleValue);
                    }
                    if (peak>=0) return QString::number(peak,'f',1)+" %";
                }
            }
        }
#endif
        return QStringLiteral("—");
    }
};

// Memory and threads while Studio starts. Works only when STUDIO_PROFILE is set, for native/compare-load.py.
static void studio_mark(const char *stage,bool threads=false){
#ifdef _WIN32
    static const bool on=qEnvironmentVariableIsSet("STUDIO_PROFILE");
    if(!on)return;
    PROCESS_MEMORY_COUNTERS_EX info{};info.cb=sizeof(info);
    K32GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&info),sizeof(info));
    int count=0;QMap<QString,int> owners;
    const auto snap=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    THREADENTRY32 entry{};entry.dwSize=sizeof(entry);
    using Query=LONG(WINAPI *)(HANDLE,int,PVOID,ULONG,PULONG);
    const auto query=reinterpret_cast<Query>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryInformationThread")));
    for(BOOL more=Thread32First(snap,&entry);more;more=Thread32Next(snap,&entry)){
        if(entry.th32OwnerProcessID!=GetCurrentProcessId())continue;
        ++count;
        if(!threads||!query)continue;
        const auto thread=OpenThread(THREAD_QUERY_INFORMATION,FALSE,entry.th32ThreadID);
        if(!thread)continue;
        void *start=nullptr;query(thread,9,&start,sizeof(start),nullptr);
        PWSTR title=nullptr;GetThreadDescription(thread,&title);
        HMODULE module=nullptr;wchar_t path[MAX_PATH]=L"?";
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,static_cast<LPCWSTR>(start),&module))GetModuleFileNameW(module,path,MAX_PATH);
        ++owners[QString::fromWCharArray(path).section('\\',-1)+" "+QString::fromWCharArray(title?title:L"")];
        LocalFree(title);CloseHandle(thread);
    }
    CloseHandle(snap);
    blog(LOG_INFO,"Studio profile: %s, %.1f MB, %d threads",stage,double(info.PrivateUsage)/1048576,count);
    for(auto it=owners.begin();it!=owners.end();++it)blog(LOG_INFO,"Studio profile thread: %s x%d",it.key().toUtf8().constData(),it.value());
#else
    (void)stage;(void)threads;
#endif
}
