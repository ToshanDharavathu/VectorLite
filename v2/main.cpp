#include "store.hpp"
#include <iostream>
#include <random>
#include <sstream>
#include <thread>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cerrno>
void require(bool ok){if(!ok)throw std::runtime_error("test failure");}
struct Temp {std::string path;Temp(){char p[]="/tmp/vectorlite2-XXXXXX";int f=mkstemp(p);if(f<0)throw std::runtime_error("mkstemp");close(f);std::filesystem::remove(p);path=p;}~Temp(){std::error_code e;std::filesystem::remove(path,e);}};
void tests(){Temp t;{
    Store s(t.path,3);s.insert(9,{1,0,0});s.insert(2,{-1,0,0});s.insert(1,{0,0,0});
    require(s.search({0,0,0},3)==s.search({0,0,0},3,false));require(s.search({0,0,0},3)[1].second==2);require(s.search({0,0,0},0).empty());s.erase(1);require(s.search({0,0,0},10).size()==2);
    bool rejected=false;try{s.insert(9,{0,0,0});}catch(const std::invalid_argument&){rejected=true;}require(rejected);
    std::mt19937 rng(1);for(int i=20;i<220;++i)s.insert(i,{double(rng()%100),double(rng()%100),double(rng()%100)});
    for(int i=0;i<100;++i){std::vector<double> q{double(rng()%100),double(rng()%100),double(rng()%100)};require(s.search(q,10)==s.search(q,10,false));}
    std::atomic<bool> ok=true;std::vector<std::thread> readers;for(int i=0;i<4;++i)readers.emplace_back([&]{for(int j=0;j<100;++j)if(s.search({0,0,0},2).size()!=2)ok=false;});
    for(int i=300;i<310;++i){s.insert(i,{2,3,4});s.erase(i);}for(auto& r:readers)r.join();require(ok);require(s.size()==202);
    }
    auto original=std::filesystem::file_size(t.path);{std::ofstream f(t.path,std::ios::binary|std::ios::app);uint16_t partial=5;f.write(reinterpret_cast<char*>(&partial),2);}
    {Store s(t.path,3);require(s.size()==202);require(s.search({0,0,0},1)[0].second==2);}require(std::filesystem::file_size(t.path)==original);
    {std::fstream f(t.path,std::ios::binary|std::ios::in|std::ios::out);f.seekg(16);char c;f.get(c);f.seekp(16);f.put(c^1);}
    bool rejected=false;try{Store s(t.path,3);}catch(const std::runtime_error&){rejected=true;}require(rejected);std::cout<<"Integrated search, recovery, corruption and concurrent access checks passed\n";
}
void bench(){std::cout<<"dimension,records,scan_median_us,kd_median_us,queries\n";for(size_t d:{3,8,32}){Temp t;Store s(t.path,d);std::mt19937 rng(42);std::uniform_real_distribution<double> u(0,1);auto make=[&]{std::vector<double> v(d);for(auto& x:v)x=u(rng);return v;};for(int i=0;i<2000;++i)s.insert(i,make());std::vector<std::vector<double>> qs;for(int i=0;i<100;++i)qs.push_back(make());std::vector<double> a,b;for(auto& q:qs)require(s.search(q,10)==s.search(q,10,false));for(auto& q:qs){for(bool indexed:{false,true}){auto st=std::chrono::steady_clock::now();auto r=s.search(q,10,indexed);auto en=std::chrono::steady_clock::now();require(r.size()==10);(indexed?b:a).push_back(std::chrono::duration<double,std::micro>(en-st).count());}}std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());std::cout<<d<<",2000,"<<(a[49]+a[50])/2<<','<<(b[49]+b[50])/2<<",100\n";}}
int main(int argc,char** argv){try{if(argc==2&&std::string(argv[1])=="--test"){tests();return 0;}if(argc==2&&std::string(argv[1])=="--bench"){bench();return 0;}if(argc!=3){std::cerr<<"Usage: vectorlite2 WAL_PATH DIMENSION\n";return 1;}size_t d=std::stoul(argv[2]);Store s(argv[1],d);std::cout<<"INSERT id vector | DELETE id | SEARCH k vector | SCAN k vector | SIZE\n";std::string line;while(std::getline(std::cin,line)){try{std::istringstream in(line);std::string cmd;in>>cmd;if(cmd=="SIZE"){std::cout<<s.size()<<'\n';continue;}if(cmd=="DELETE"){int32_t id;if(!(in>>id))throw std::runtime_error("expected id");s.erase(id);}else if(cmd=="INSERT"||cmd=="SEARCH"||cmd=="SCAN"){int32_t value;if(!(in>>value))throw std::runtime_error("expected id or k");std::vector<double> v(d);for(auto& x:v)if(!(in>>x))throw std::runtime_error("expected vector");if(cmd=="INSERT")s.insert(value,v);else{if(value<0)throw std::runtime_error("negative k");for(auto [distance,id]:s.search(v,static_cast<size_t>(value),cmd=="SEARCH"))std::cout<<id<<' '<<distance<<'\n';}}else throw std::runtime_error("unknown command");}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}}}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
