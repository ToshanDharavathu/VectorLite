#pragma once
#include <algorithm>
#include <cmath>
#include <cerrno>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <numeric>
#include <queue>
#include <shared_mutex>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include <fcntl.h>
#include <unistd.h>

// Educational implementation. AI-generated scaffold; single process, one writer.
class Store {
public:
    using Hit = std::pair<double, int32_t>;
private:
    using Bytes = std::vector<uint8_t>;
    struct Node { size_t slot; int left=-1, right=-1; };
    size_t dim_;
    std::vector<double> data_;
    std::vector<int32_t> ids_;
    std::unordered_map<int32_t,size_t> slots_;
    std::vector<Node> tree_;
    bool dirty_=true, failed_=false;
    int root_=-1;
    mutable std::shared_mutex mu_;
    int fd_=-1;
    static uint32_t checksum(const Bytes& b) {
        uint32_t h=2166136261u;
        for(auto c:b) { h^=c; h*=16777619u; }
        return h;
    }
    template<class T> static void put(Bytes& b,T v) {
        const auto* p=reinterpret_cast<const uint8_t*>(&v);
        b.insert(b.end(),p,p+sizeof(T));
    }
    template<class T> static T get(const Bytes& b,size_t& pos) {
        if(pos>b.size() || sizeof(T)>b.size()-pos) throw std::runtime_error("truncated field");
        T x; std::memcpy(&x,b.data()+pos,sizeof(T)); pos+=sizeof(T); return x;
    }
    void validate(const std::vector<double>& v) const {
        if(v.size()!=dim_ || std::any_of(v.begin(),v.end(),[](double x){return !std::isfinite(x)||std::abs(x)>1e100;})) throw std::invalid_argument("invalid vector");
    }
    void write_all(const void* p,size_t n) {
        auto b=static_cast<const uint8_t*>(p);
        while(n) { auto w=::write(fd_,b,n); if(w<0 && errno==EINTR) continue; if(w<=0) throw std::runtime_error("WAL write failed"); b+=w; n-=static_cast<size_t>(w); }
    }
    void append(const Bytes& b) {
        if(failed_) throw std::runtime_error("store requires reopen");
        uint32_t len=static_cast<uint32_t>(b.size()), hash=checksum(b);
        try { write_all(&len,sizeof(len)); write_all(&hash,sizeof(hash)); write_all(b.data(),b.size()); if(::fsync(fd_)!=0) throw std::runtime_error("WAL sync failed"); }
        catch(...) {failed_=true; throw;}
    }
    void insert_mem(int32_t id,const std::vector<double>& v) {
        if(slots_.count(id)) throw std::runtime_error("duplicate id");
        slots_[id]=ids_.size(); ids_.push_back(id); data_.insert(data_.end(),v.begin(),v.end()); dirty_=true;
    }
    void erase_mem(int32_t id) {
        auto it=slots_.find(id); if(it==slots_.end()) throw std::runtime_error("unknown id");
        size_t s=it->second,last=ids_.size()-1;
        if(s!=last) { std::copy_n(data_.begin()+last*dim_,dim_,data_.begin()+s*dim_); ids_[s]=ids_[last]; slots_[ids_[s]]=s; }
        slots_.erase(it); ids_.pop_back(); data_.resize(ids_.size()*dim_); dirty_=true;
    }
    void replay(const Bytes& b) {
        size_t pos=0; auto op=get<uint8_t>(b,pos); auto id=get<int32_t>(b,pos);
        if(op==1) { if(b.size()!=5+dim_*sizeof(double)) throw std::runtime_error("bad insert record"); std::vector<double> v(dim_); for(auto& x:v)x=get<double>(b,pos); validate(v); insert_mem(id,v); }
        else if(op==2 && b.size()==5) erase_mem(id);
        else throw std::runtime_error("bad WAL operation");
    }
    int build(std::vector<size_t>& order,size_t lo,size_t hi,size_t depth) {
        if(lo==hi)return -1;
        size_t axis=depth%dim_,mid=lo+(hi-lo)/2;
        std::nth_element(order.begin()+lo,order.begin()+mid,order.begin()+hi,[&](size_t a,size_t b){auto x=data_[a*dim_+axis],y=data_[b*dim_+axis];return x==y?ids_[a]<ids_[b]:x<y;});
        int idx=static_cast<int>(tree_.size());tree_.push_back({order[mid]});
        int l=build(order,lo,mid,depth+1),r=build(order,mid+1,hi,depth+1);
        tree_[idx].left=l;tree_[idx].right=r;return idx;
    }
    void rebuild() {
        tree_.clear();std::vector<size_t> order(ids_.size());std::iota(order.begin(),order.end(),0);root_=build(order,0,order.size(),0);dirty_=false;
    }
    double distance(size_t s,const std::vector<double>& q) const {
        double sum=0;for(size_t i=0;i<dim_;++i){double d=data_[s*dim_+i]-q[i];sum+=d*d;}return sum;
    }
    void offer(std::priority_queue<Hit>& h,size_t k,Hit v) const {if(h.size()<k)h.push(v);else if(v<h.top()){h.pop();h.push(v);}}
    void visit(int idx,size_t depth,const std::vector<double>& q,size_t k,std::priority_queue<Hit>& h) const {
        if(idx<0)return;
        const auto& n=tree_[idx];offer(h,k,{distance(n.slot,q),ids_[n.slot]});
        size_t axis=depth%dim_;double delta=q[axis]-data_[n.slot*dim_+axis];
        int near=delta<0?n.left:n.right,far=delta<0?n.right:n.left;
        visit(near,depth+1,q,k,h);if(h.size()<k || delta*delta<=h.top().first)visit(far,depth+1,q,k,h);
    }
    std::vector<Hit> search_locked(const std::vector<double>& q,size_t k,bool indexed) const {
        if(failed_)throw std::runtime_error("store requires reopen");
        k=std::min(k,ids_.size());if(!k)return {};
        std::priority_queue<Hit> h;
        if(indexed)visit(root_,0,q,k,h);else for(size_t s=0;s<ids_.size();++s)offer(h,k,{distance(s,q),ids_[s]});
        std::vector<Hit> out;while(!h.empty()){out.push_back(h.top());h.pop();}std::reverse(out.begin(),out.end());return out;
    }
public:
    Store(const std::string& path,size_t dim):dim_(dim) {
        if(!dim || dim>1024)throw std::invalid_argument("dimension must be 1..1024");
        // Native-endian binary format, checksummed records. A partial final record is recovered.
        bool exists=std::filesystem::exists(path); uintmax_t good=0;
        if(exists) {
            std::ifstream f(path,std::ios::binary);char magic[4];uint32_t d;
            if(!f.read(magic,4)||std::memcmp(magic,"VL2A",4)||!f.read(reinterpret_cast<char*>(&d),4)||d!=dim_)throw std::runtime_error("bad WAL header or dimension");
            good=8;
            while(true){uint32_t len=0,hash=0;f.read(reinterpret_cast<char*>(&len),4);if(f.gcount()!=4){if(f.bad())throw std::runtime_error("WAL read failed");break;}
                if(len!=5 && len!=5+dim_*sizeof(double))throw std::runtime_error("invalid WAL length");
                if(!f.read(reinterpret_cast<char*>(&hash),4)){if(f.bad())throw std::runtime_error("WAL read failed");break;}
                Bytes b(len);if(!f.read(reinterpret_cast<char*>(b.data()),len)){if(f.bad())throw std::runtime_error("WAL read failed");break;}
                if(checksum(b)!=hash)throw std::runtime_error("WAL checksum mismatch");
                replay(b);good+=8+len;
            }
            f.close();if(std::filesystem::file_size(path)!=good)std::filesystem::resize_file(path,good);
        }
        fd_=::open(path.c_str(),O_WRONLY|O_CREAT|O_APPEND,0600);if(fd_<0)throw std::runtime_error("cannot open WAL");
        try {if(!exists){uint32_t d=static_cast<uint32_t>(dim_);write_all("VL2A",4);write_all(&d,4);if(::fsync(fd_)!=0)throw std::runtime_error("header sync failed");}}
        catch(...){::close(fd_);throw;}
    }
    ~Store(){if(fd_>=0)::close(fd_);}
    Store(const Store&)=delete;Store& operator=(const Store&)=delete;
    void insert(int32_t id,const std::vector<double>& v) {
        validate(v);std::unique_lock lock(mu_);if(slots_.count(id))throw std::invalid_argument("duplicate id");Bytes b;put<uint8_t>(b,1);put(b,id);for(auto x:v)put(b,x);append(b);try{insert_mem(id,v);}catch(...){failed_=true;throw;}
    }
    void erase(int32_t id){std::unique_lock lock(mu_);if(!slots_.count(id))throw std::invalid_argument("unknown id");Bytes b;put<uint8_t>(b,2);put(b,id);append(b);try{erase_mem(id);}catch(...){failed_=true;throw;}}
    std::vector<Hit> search(const std::vector<double>& q,size_t k,bool indexed=true) {
        validate(q);{std::shared_lock lock(mu_);if(!indexed||!dirty_)return search_locked(q,k,indexed);}
        std::unique_lock lock(mu_);if(dirty_)rebuild();return search_locked(q,k,true);
    }
    size_t size()const{std::shared_lock lock(mu_);return ids_.size();}
};
