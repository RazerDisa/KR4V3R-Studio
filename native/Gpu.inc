#ifdef _WIN32
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>
#include <tlhelp32.h>
#pragma comment(lib, "pdh.lib")
#endif
// The busiest GPU engine: the part of this process and of the whole computer. Below zero is unknown.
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
    struct Use {double own=-1,all=-1;};
    Use use() const {
        Use found;
#ifdef _WIN32
        if (counter && PdhCollectQueryData(query)==ERROR_SUCCESS) {
            DWORD bytes=0, count=0;
            if (PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&count,nullptr)==PDH_MORE_DATA && bytes<16777216) {
                std::vector<unsigned char> data(bytes);
                auto *items=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(data.data());
                if (PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&count,items)==ERROR_SUCCESS) {
                    const QString prefix=QStringLiteral("pid_%1_").arg(GetCurrentProcessId());
                    QHash<QString,double> engines;
                    for (DWORD i=0;i<count;++i) {
                        const auto &v=items[i].FmtValue;
                        if (v.CStatus!=PDH_CSTATUS_VALID_DATA && v.CStatus!=PDH_CSTATUS_NEW_DATA) continue;
                        const auto name=QString::fromWCharArray(items[i].szName);
                        if (name.startsWith(prefix)) found.own=qMax(found.own,v.doubleValue);
                        auto &sum=engines[name.section("_luid_",1)];sum+=v.doubleValue;   // one engine, all programs
                        found.all=qMax(found.all,qMin(100.0,sum));
                    }
                }
            }
        }
#endif
        return found;
    }
    QString read() const {
        const auto own=use().own;
        return own>=0?QString::number(own,'f',1)+" %":QStringLiteral("—");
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
    struct {DWORD cb;SIZE_T cbAllocated,cbCommitted,cbReserved,cbMaxReserve;} heap{};heap.cb=sizeof(heap);
    using Summary=BOOL(WINAPI *)(HANDLE,DWORD,void *);
    if(const auto summary=reinterpret_cast<Summary>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"HeapSummary"))))summary(GetProcessHeap(),0,&heap);
    blog(LOG_INFO,"Studio profile: %s, %.1f MB, %d threads, heap %.1f of %.1f MB",stage,double(info.PrivateUsage)/1048576,count,double(heap.cbAllocated)/1048576,double(heap.cbCommitted)/1048576);
    if(threads){
        // Which allocations hold the private memory: sizes of whole reservations, largest first.
        QMap<quintptr,QPair<size_t,DWORD>> regions;size_t images=0;
        MEMORY_BASIC_INFORMATION part{};
        for(char *at=nullptr;VirtualQuery(at,&part,sizeof(part));at=static_cast<char *>(part.BaseAddress)+part.RegionSize){
            if(part.State!=MEM_COMMIT)continue;
            if(part.Type==MEM_PRIVATE){auto &r=regions[reinterpret_cast<quintptr>(part.AllocationBase)];r.first+=part.RegionSize;r.second=part.Protect;}
            else if(part.Type==MEM_IMAGE&&(part.Protect&(PAGE_READWRITE|PAGE_EXECUTE_READWRITE)))images+=part.RegionSize;
        }
        QList<size_t> sizes;size_t all=0;for(const auto &r:regions){sizes<<r.first;all+=r.first;}
        std::sort(sizes.begin(),sizes.end(),[](size_t a,size_t b){return a>b;});
        QStringList top;for(int i=0;i<qMin(24,int(sizes.size()));++i)top<<QString::number(double(sizes.at(i))/1048576,'f',1);
        blog(LOG_INFO,"Studio profile: private %.1f MB in %d parts, written images %.1f MB, largest %s",double(all)/1048576,int(sizes.size()),double(images)/1048576,top.join(' ').toUtf8().constData());
    }
    for(auto it=owners.begin();it!=owners.end();++it)blog(LOG_INFO,"Studio profile thread: %s x%d",it.key().toUtf8().constData(),it.value());
#else
    (void)stage;(void)threads;
#endif
}
