#include "af/NodeGraph.h"
#include <limits>
namespace af {
uint64_t hash64(uint64_t x){
    x+=0x9e3779b97f4a7c15ull;x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;
    x=(x^(x>>27))*0x94d049bb133111ebull;return x^(x>>31);
}
uint64_t digestBytes(const void* data,size_t n,uint64_t start){
    const auto* b=static_cast<const unsigned char*>(data);
    for(size_t i=0;i<n;++i)start=(start^b[i])*1099511628211ull;
    return start;
}
Arena::Arena(size_t bytes){
    if(bytes>std::numeric_limits<size_t>::max()-128)return;
    capacity=bytes;storage.reset(new std::byte[bytes+64]);
    base=reinterpret_cast<std::byte*>((reinterpret_cast<uintptr_t>(storage.get())+63)&~uintptr_t(63));
}
static_assert(std::atomic<size_t>::is_always_lock_free);
struct Jobs::Impl {
    alignas(64) std::atomic<size_t> next{0};
    alignas(64) std::atomic<unsigned> epoch{0};
    alignas(64) std::atomic<unsigned> remaining{0};
    alignas(64) std::vector<std::thread> workers;
    Task task{};void* context{};size_t size{};
    void claim(){
        for(;;){
            const size_t i=next.fetch_add(1,std::memory_order_relaxed);
            if(i>=size)break;
            task(context,i);
        }
    }
    void worker(){
        unsigned seen=0;
        for(;;){
            epoch.wait(seen,std::memory_order_acquire);
            seen=epoch.load(std::memory_order_acquire);
            if(!task)return;
            claim();
            if(remaining.fetch_sub(1,std::memory_order_acq_rel)==1)remaining.notify_one();
        }
    }
    void publish(){epoch.fetch_add(1,std::memory_order_release);epoch.notify_all();}
    ~Impl(){task=nullptr;publish();for(auto& w:workers)w.join();}
};
Jobs::Jobs(unsigned n):impl(std::make_unique<Impl>()){
    n=std::clamp(n?n:std::thread::hardware_concurrency(),1u,64u);
    impl->workers.reserve(n-1);
    for(unsigned i=1;i<n;++i)impl->workers.emplace_back([p=impl.get()]{p->worker();});
}
Jobs::~Jobs()=default;
unsigned Jobs::count()const{return unsigned(impl->workers.size())+1;}
void Jobs::dispatch(size_t n,Task fn,void* ctx){
    auto& p=*impl;
    if(n<2||p.workers.empty()){for(size_t i=0;i<n;++i)fn(ctx,i);return;}
    p.task=fn;p.context=ctx;p.size=n;
    p.next.store(0,std::memory_order_relaxed);
    p.remaining.store(unsigned(p.workers.size()),std::memory_order_relaxed);
    p.publish();p.claim();
    while(unsigned active=p.remaining.load(std::memory_order_acquire))p.remaining.wait(active,std::memory_order_acquire);
}
uint8_t NodeGraph::add(NodeOp kind,int freq,float gain,float offset,uint8_t a,uint8_t b){
    if(size>=capacity || freq<1||freq>1024 || !std::isfinite(gain)||!std::isfinite(offset)
       ||(a!=none&&a>=size)||(b!=none&&b>=size)||unsigned(kind)>unsigned(NodeOp::Patch))return none;
    const bool combine=kind==NodeOp::Add||kind==NodeOp::Multiply||kind==NodeOp::Mix;
    if(combine&&(a==none||b==none))return none;
    if(kind==NodeOp::Erode&&a==none)return none;
    const uint8_t i=size++;op[i]=kind;period[i]=uint16_t(freq);
    scale[i]=gain;bias[i]=offset;left[i]=a;right[i]=b;
    if(a!=none) consumers[a]|=1u<<i;
    if(b!=none) consumers[b]|=1u<<i;
    dirty|=1u<<i;return i;
}
void NodeGraph::invalidate(uint8_t node){
    if(node>=size)return;
    uint32_t mask=1u<<node;
    for(unsigned i=node;i<size;++i)if(mask&(1u<<i))mask|=consumers[i];
    dirty|=mask;
}
bool NodeGraph::set(uint8_t i,float gain,float offset){
    if(i>=size||!std::isfinite(gain)||!std::isfinite(offset))return false;
    if(gain!=scale[i]||offset!=bias[i]){scale[i]=gain;bias[i]=offset;invalidate(i);}
    return true;
}
bool NodeGraph::valid()const{
    if(size<1||size>capacity)return false;
    NodeGraph g;
    for(uint8_t i=0;i<size;++i){
        if(std::abs(scale[i])>16||std::abs(bias[i])>16||g.add(op[i],period[i],scale[i],bias[i],left[i],right[i])==none)return false;
    }
    return true;
}
}
