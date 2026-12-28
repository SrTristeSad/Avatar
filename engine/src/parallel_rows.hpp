#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <vector>

namespace avatar::detail {
constexpr unsigned maxRenderWorkers=8;
inline unsigned resolveRenderWorkers(unsigned requested){
    if(requested>maxRenderWorkers)throw std::invalid_argument("render worker count exceeds 8");
    if(requested)return requested;
    return std::clamp(std::thread::hardware_concurrency(),1u,4u);
}
// Read-only source and disjoint destination rows. Large jobs distribute
// small row groups dynamically; small thumbnails stay on the caller thread.
template<class F> void parallelRows(int first,int last,int width,unsigned requested,const F& fn){
    constexpr std::size_t pixelsPerWorker=65536;
    constexpr int chunk=16;
    auto area=static_cast<std::size_t>(last-first)*width;
    unsigned workers=std::min(resolveRenderWorkers(requested),
        static_cast<unsigned>(std::max<std::size_t>(1,area/pixelsPerWorker)));
    workers=std::min(workers,static_cast<unsigned>((last-first+chunk-1)/chunk));
    if(workers<=1){fn(first,last);return;}
    std::atomic<int> next{first};
    std::atomic<bool> failed{false};
    std::array<std::exception_ptr,maxRenderWorkers> errors{};
    auto run=[&](unsigned n){
        try{
            while(!failed.load(std::memory_order_relaxed)){
                int start=next.fetch_add(chunk,std::memory_order_relaxed);
                if(start>=last)break;
                fn(start,std::min(start+chunk,last));
            }
        }catch(...){errors[n]=std::current_exception();failed.store(true,std::memory_order_relaxed);}
    };
    std::vector<std::jthread> threads;
    threads.reserve(workers-1);
    for(unsigned n=1;n<workers;++n){
        try{threads.emplace_back(run,n);}
        catch(const std::system_error&){break;} // caller + existing workers drain remaining rows
    }
    run(0);
    for(auto& t:threads)t.join();
    for(const auto& error:errors)if(error)std::rethrow_exception(error);
}
}
