// AI-assisted educational experiment: exact k-nearest-neighbour search.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <numeric>
#include <queue>
#include <random>
#include <stdexcept>
#include <vector>
using Point=std::vector<double>;
using Hit=std::pair<double,int>;
using Clock=std::chrono::steady_clock;
double distance2(const Point& a,const Point& b){double s=0; for(size_t j=0;j<a.size();++j){double x=a[j]-b[j];s+=x*x;}return s;}
std::vector<Hit> scan(const std::vector<Point>& p,const Point& q,size_t k){std::vector<Hit> r;for(size_t i=0;i<p.size();++i)r.emplace_back(distance2(p[i],q),int(i));k=std::min(k,r.size());std::partial_sort(r.begin(),r.begin()+k,r.end());r.resize(k);return r;}
class KDTree {
 struct Node{int id,left=-1,right=-1;size_t axis;};
 const std::vector<Point>& p;std::vector<Node> nodes;int root;
 int build(std::vector<int>& ids,size_t lo,size_t hi,size_t depth){if(lo==hi)return -1;size_t axis=depth%p[0].size(),mid=lo+(hi-lo)/2;std::nth_element(ids.begin()+lo,ids.begin()+mid,ids.begin()+hi,[&](int a,int b){return p[a][axis]==p[b][axis]?a<b:p[a][axis]<p[b][axis];});int idx=int(nodes.size());nodes.push_back({ids[mid],-1,-1,axis});int l=build(ids,lo,mid,depth+1),r=build(ids,mid+1,hi,depth+1);nodes[idx].left=l;nodes[idx].right=r;return idx;}
 void visit(int i,const Point& q,size_t k,std::priority_queue<Hit>& heap,size_t& visited)const{if(i<0)return;const Node& n=nodes[i];++visited;Hit h{distance2(p[n.id],q),n.id};if(heap.size()<k)heap.push(h);else if(h<heap.top()){heap.pop();heap.push(h);}double delta=q[n.axis]-p[n.id][n.axis];int near=delta<0?n.left:n.right,far=delta<0?n.right:n.left;visit(near,q,k,heap,visited);if(heap.size()<k || delta*delta<=heap.top().first)visit(far,q,k,heap,visited);}
public:
 explicit KDTree(const std::vector<Point>& points):p(points){std::vector<int> ids(p.size());std::iota(ids.begin(),ids.end(),0);nodes.reserve(p.size());root=build(ids,0,ids.size(),0);}
 std::vector<Hit> nearest(const Point& q,size_t k,size_t& visited)const{visited=0;k=std::min(k,p.size());if(!k)return {};std::priority_queue<Hit> heap;visit(root,q,k,heap,visited);std::vector<Hit> r;while(!heap.empty()){r.push_back(heap.top());heap.pop();}std::reverse(r.begin(),r.end());return r;}
 size_t index_bytes()const{return nodes.capacity()*sizeof(Node);}
};
int main(){std::mt19937 gen(42);std::uniform_real_distribution<double> u(0,1);std::cout<<"dim,records,scan_us,kd_us,build_ms,index_node_bytes,mean_visited\n";for(int dim:{3,8,32})for(int n:{1000,10000,50000}){std::vector<Point> p(n,Point(dim)),q(50,Point(dim));for(auto& a:p)for(auto& x:a)x=u(gen);for(auto& a:q)for(auto& x:a)x=u(gen);auto a=Clock::now();KDTree tree(p);double build=std::chrono::duration<double,std::milli>(Clock::now()-a).count();std::vector<std::vector<Hit>> expected;expected.reserve(q.size());a=Clock::now();for(auto& x:q)expected.push_back(scan(p,x,10));double scan_us=std::chrono::duration<double,std::micro>(Clock::now()-a).count()/q.size();size_t visits=0;std::vector<std::vector<Hit>> actual;actual.reserve(q.size());a=Clock::now();for(auto& x:q){size_t v;actual.push_back(tree.nearest(x,10,v));visits+=v;}double kd_us=std::chrono::duration<double,std::micro>(Clock::now()-a).count()/q.size();if(actual!=expected)throw std::runtime_error("results mismatch");std::cout<<dim<<','<<n<<','<<scan_us<<','<<kd_us<<','<<build<<','<<tree.index_bytes()<<','<<double(visits)/q.size()<<'\n';}std::cout<<"All 450 queries matched exact scan.\n";}
