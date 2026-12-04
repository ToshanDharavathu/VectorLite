#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
struct Row { string name; vector<double> v; };
class Database {
 map<int,Row> rows; size_t dim;
public:
 explicit Database(size_t d=3):dim(d){if(!d) throw invalid_argument("dimension");}
 void insert(int id,string name,vector<double> v){if(v.size()!=dim || any_of(v.begin(),v.end(),[](double x){return !isfinite(x);})) throw invalid_argument("vector"); if(!rows.emplace(id,Row{move(name),move(v)}).second) throw invalid_argument("duplicate id");}
 const Row& get(int id) const {return rows.at(id);}
 void erase(int id){rows.erase(id);}
 size_t size() const{return rows.size();}
 vector<pair<double,int>> nearest(const vector<double>& q,size_t k) const {
 if(q.size()!=dim || any_of(q.begin(),q.end(),[](double x){return !isfinite(x);})) throw invalid_argument("query vector");
 vector<pair<double,int>> r; for(auto& [id,row]:rows){double d=0;for(size_t i=0;i<dim;++i){double x=q[i]-row.v[i];d+=x*x;}r.emplace_back(d,id);}
 k=min(k,r.size()); partial_sort(r.begin(),r.begin()+k,r.end());r.resize(k);return r;}
 void save(const string& path) const {ofstream f(path); f<<dim<<' '<<rows.size()<<'\n'<<setprecision(17);for(auto& [id,row]:rows){f<<id<<' '<<quoted(row.name);for(double x:row.v) f<<' '<<x;f<<'\n';}if(!f) throw runtime_error("write failed");}
 static Database load(const string& path){ifstream f(path);size_t d,n;if(!(f>>d>>n)) throw runtime_error("bad header");Database db(d);for(size_t i=0;i<n;++i){int id;string name;vector<double> v(d);if(!(f>>id>>quoted(name)))throw runtime_error("bad row");for(auto& x:v)if(!(f>>x))throw runtime_error("bad vector");db.insert(id,name,v);}return db;}
 void execute(const string& s){istringstream in(s);string cmd,word;int id;if(!(in>>cmd))return;
 if(cmd=="INSERT"){string name;vector<double> v(dim);if(!(in>>id>>quoted(name)))throw runtime_error("INSERT id name vector");for(auto& x:v)if(!(in>>x))throw runtime_error("missing vector");insert(id,name,v);}
 else if(cmd=="SELECT"){if(!(in>>word>>id)||word!="ID")throw runtime_error("SELECT ID id");cout<<get(id).name<<'\n';}
 else if(cmd=="DELETE"){if(!(in>>id))throw runtime_error("DELETE id");erase(id);}
 else if(cmd=="NEAREST"){size_t k;vector<double> q(dim);if(!(in>>k))throw runtime_error("missing k");for(auto& x:q)if(!(in>>x))throw runtime_error("missing query");for(auto [d,i]:nearest(q,k))cout<<i<<' '<<d<<'\n';}
 else if(cmd=="SAVE"){if(!(in>>word))throw runtime_error("missing path");save(word);}else if(cmd=="LOAD"){if(!(in>>word))throw runtime_error("missing path");*this=load(word);}else throw runtime_error("unknown command");}
};
void check(bool b){if(!b)throw runtime_error("test failed");}
int main(int argc,char** argv){string mode=argc>1?argv[1]:"";if(mode=="--test"){Database d;d.insert(2,"two",{1,0,0});d.insert(1,"one",{0,0,0});check(d.nearest({0,0,0},1)[0].second==1);check(d.nearest({0,0,0},0).empty());check(d.nearest({0,0,0},99).size()==2);bool rejected=false;try{d.insert(1,"dup",{0,0,0});}catch(const invalid_argument&){rejected=true;}check(rejected);d.save("vectorlite_test.db");auto e=Database::load("vectorlite_test.db");check(e.get(2).name=="two");e.erase(2);check(e.size()==1);remove("vectorlite_test.db");cout<<"PASS\n";}
 else if(mode=="--bench"){mt19937 gen(42);uniform_real_distribution<double> u(0,1);for(int n:{1000,10000,50000}){Database d(32);for(int i=0;i<n;++i){vector<double> v(32);for(auto& x:v)x=u(gen);d.insert(i,"item",v);}auto start=chrono::steady_clock::now();long sum=0;for(int j=0;j<50;++j){vector<double> q(32);for(auto& x:q)x=u(gen);sum+=d.nearest(q,10)[0].second;}cout<<n<<" rows, mean query us="<<chrono::duration<double,micro>(chrono::steady_clock::now()-start).count()/50<<", checksum="<<sum<<'\n';}}
 else {Database d;string line;cout<<"INSERT id quoted_name x y z | SELECT ID id | DELETE id | NEAREST k x y z | SAVE file | LOAD file\n";while(getline(cin,line))try{d.execute(line);}catch(const exception& e){cerr<<e.what()<<'\n';}}}
