#include <gecode/int.hh>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <libproc.h>
#include <sys/resource.h>
#include <unistd.h>
using namespace Gecode;
struct Ranges {
  const int* p; int left;
  bool operator()() const { return left>0; }
  void operator++() { p+=2; --left; }
  int min()const{return p[0];} int max()const{return p[1];}
  unsigned int width()const{return static_cast<unsigned int>(p[1]-p[0]+1);}
};
class S: public Space {
public:
  IntVarArray x;
  S(int n,const IntSet& d):x(*this,n,d){}
  S(S& s):Space(s){x.update(*this,s.x);}
  Space* copy() override{return new S(*this);}
};
static uint64_t instructions() {
  rusage_info_v4 ru{};
  if(proc_pid_rusage(getpid(),RUSAGE_INFO_V4,reinterpret_cast<rusage_info_t*>(&ru))) return 0;
  return ru.ri_instructions;
}
int main(int argc,char** argv) {
  if(argc!=4)return 2;
  const char* op=argv[1]; int r=atoi(argv[2]), batches=atoi(argv[3]);
  if(r<1||batches<1)return 2;
  const int n=std::min(8192,262144/r);
  std::vector<int> raw;
  bool singleton=strcmp(op,"delete_first")==0;
  for(int k=0;k<r;k++){raw.push_back(k*256);raw.push_back(k*256+(singleton?0:127));}
  Ranges it{raw.data(),r}; IntSet d(it);
  uint64_t ins=0,checksum=0,units=0; double ns=0;
  for(int batch=-1;batch<batches;batch++) {
    S* s=new S(n,d); s->status();
    uint64_t ci=0, count=0;
    const auto i0=instructions();const auto t0=std::chrono::steady_clock::now();
    if(strcmp(op,"iterate")==0) {
      for(int rep=0;rep<64;rep++)for(int j=0;j<n;j++) {
        for(IntVarRanges q(s->x[j]);q();++q)ci+=static_cast<unsigned int>(q.min())+static_cast<unsigned int>(q.max());
      }
      count=uint64_t(64)*n*r;
    } else if(strcmp(op,"clone")==0) {
      for(int rep=0;rep<32;rep++){S* c=static_cast<S*>(s->clone());ci+=c->x[0].size();delete c;}
      count=uint64_t(32)*n;
    } else {
      bool endpoint=(strcmp(op,"lower_endpoint")==0||strcmp(op,"upper_endpoint")==0);
      const int reps=endpoint?32:1;
      auto apply=[&](auto tell) {
        for(int k=0;k<reps;k++)for(int j=0;j<n;j++) {
          Int::IntView v(s->x[j]);
          ci+=static_cast<unsigned int>(tell(v,k));
        }
      };
      if(strcmp(op,"lower_endpoint")==0)apply([&](Int::IntView& v,int k){return v.gq(*s,k+1);});
      else if(strcmp(op,"upper_endpoint")==0)apply([&](Int::IntView& v,int k){return v.lq(*s,(r-1)*256+126-k);});
      else if(strcmp(op,"drop_first")==0)apply([&](Int::IntView& v,int){return v.gq(*s,256);});
      else if(strcmp(op,"keep_last")==0)apply([&](Int::IntView& v,int){return v.gq(*s,(r-1)*256);});
      else if(strcmp(op,"split_first")==0)apply([&](Int::IntView& v,int){return v.nq(*s,64);});
      else if(strcmp(op,"delete_first")==0)apply([&](Int::IntView& v,int){return v.nq(*s,0);});
      else if(strcmp(op,"assign_min")==0)apply([&](Int::IntView& v,int){return v.eq(*s,0);});
      else return 3;
      count=uint64_t(n)*reps;
    }
    const auto t1=std::chrono::steady_clock::now();const auto i1=instructions();
    // Observe final public domains outside the measurement interval.
    for(int j=0;j<n;j++)ci+=s->x[j].size()+s->x[j].min()+s->x[j].max();
    if(batch>=0){ns+=std::chrono::duration<double,std::nano>(t1-t0).count();ins+=i1-i0;checksum+=ci;units+=count;}
    delete s;
  }
  printf("{\"op\":\"%s\",\"ranges\":%d,\"variables\":%d,\"batches\":%d,\"units\":%llu,\"ns\":%.0f,\"instructions\":%llu,\"checksum\":%llu}\n",op,r,n,batches,(unsigned long long)units,ns,(unsigned long long)ins,(unsigned long long)checksum);
}
