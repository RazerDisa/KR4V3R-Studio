#ifdef _WIN32
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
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
