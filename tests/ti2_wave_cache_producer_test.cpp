#include "virion/ti2_wave_cache_resources.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
namespace c=virion::ti2::wave_cache;namespace r=virion::ti2::resource_completion;
struct Memory {
 std::vector<int> x=std::vector<int>(0xc0000),y=std::vector<int>(0x20000);
 int& at(c::Space space,unsigned address){return space==c::Space::y&&address<0x20000?y[address]:x[address];}
 std::optional<int> read(c::Space space,unsigned address)const noexcept {if(address>=x.size())return {};return space==c::Space::y&&address<0x20000?y[address]:x[address];}
 void apply(const c::Writes& writes){for(std::size_t i=0;i<writes.size();++i){const auto& e=*writes.at(i);at(e.address>>24?c::Space::y:c::Space::x,e.address&0xffffffu)=e.value;}}
};
static r::State manager(Memory& memory){r::State m;m.configured=true;m.heap={memory.x.data()+0x90000,0x90000,0x20000};m.free.base=0x53983;m.free.end=0x53985;m.free.limit=0x53b03;m.free.total=0x20000;m.free.entries[0]={0x90000,0x20000};m.originalR3=0x71234;return m;}
static void synthetic(Memory& m){m.x[0x5ff2d]=0x68000;m.x[0x68000]=3;m.x[0x68001]=3;m.x[0x68002]=0;m.x[0x68003]=3000000;for(unsigned i=0;i<16;++i)m.x[0x68004+i]=int(0x7f0040+i*717u);m.x[0x5fe51]=0x68040;const std::array<int,6> row{{33,1,61,16,0,0x7fffff}};for(unsigned i=0;i<row.size();++i)m.x[0x68040+i]=row[i];m.y[0x16]=1;}
int main(int argc,char**argv){assert(argc==1||argc==2);Memory m;synthetic(m);if(argc==2){std::ifstream file(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});auto resource=std::make_unique<c::Resources>();const auto parsed=c::Resources::parse(bytes.data(),bytes.size());assert(parsed);*resource=*parsed;assert(!c::Resources::parse(bytes.data(),bytes.size()-1)&&!c::Resources::parse(nullptr,bytes.size()));for(unsigned i=0;i<32;++i){auto bad=bytes;bad[i]^=1;assert(!c::Resources::parse(bad.data(),bad.size()));}const auto zero=resource->sourceZero();assert(zero&&zero->valid()&&zero->frames==1&&zero->bands.size()==1&&zero->bands[0].scale==512&&zero->samples.size()==1025);assert(!resource->bootWord(c::Space::x,0x6f8bd));for(unsigned at=0x5f786;at<0x6f8bd;++at)if(const auto w=resource->bootWord(c::Space::x,at))m.x[at]=*w;}
 const auto read=[&](c::Space space,unsigned at)noexcept{return m.read(space,at);};auto state=manager(m);auto plan=std::make_unique<c::Plan>(),copy=std::make_unique<c::Plan>();auto writes=std::make_unique<c::Writes>();
 // Resource0's literal static definition and pending5FB90 remain distinct.
 c::Lookup lookup;assert(c::lookup(0,read,*writes,lookup)==c::Status::applied&&lookup.definition==0x5fb87&&writes->size()==0);assert(c::lookup(65536,read,*writes,lookup)==c::Status::applied&&lookup.queued&&lookup.definition==0x5fb90&&m.x[0x5ff2e]==0);m.apply(*writes);assert(m.x[0x5ff2e]==0x5fb90);
 c::Pending pending;assert(c::selectPending(read,*writes,pending)==c::Status::applied&&pending.found&&pending.slot==0x5ff2e);m.apply(*writes);const unsigned packedSource=unsigned(m.x[0x5fba2]);
 for(unsigned at=0x200;at<0xa00;++at){m.x[at]=int(at)*111-700000;m.y[at]=500000-int(at)*73;}const auto lowX=std::vector<int>(m.x.begin()+0x200,m.x.begin()+0xa00),lowY=std::vector<int>(m.y.begin()+0x200,m.y.begin()+0xa00);
 assert(c::saveWorkspace(read,state,*plan)==c::Status::applied);const unsigned saved=unsigned(*c::staged(plan->writes,c::Space::y,0x5fbaa));m.apply(plan->writes);state=plan->manager;assert(saved==0x90000&&state.free.total==0x20000-0xe00);
 c::Spectrum spectrum;*copy=*plan;const auto heapBefore=m.x;const auto total=state.free.total;
 const unsigned frameCount=unsigned(m.x[0x5fba4]),exponent=unsigned(m.x[0x5fb9e]);const unsigned groups=unsigned((2*(std::uint64_t(frameCount)*(1u<<exponent)+3)*0x2aaaaa)>>24);
 const auto missingTail=[&](c::Space space,unsigned at)noexcept->std::optional<int>{if(at==packedSource+groups)return {};return read(space,at);};
 assert(c::decodeSpectrum(missingTail,state,*plan,spectrum)==c::Status::missingWord&&m.x==heapBefore&&state.free.total==total&&plan->writes.size()==copy->writes.size());
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(c::decodeSpectrum(read,state,*plan,spectrum)==c::Status::applied&&spectrum.producedWords==groups*3&&spectrum.sourceCursor==packedSource+groups+1&&m.x==heapBefore);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 m.apply(plan->writes);state=plan->manager;assert(spectrum.first==saved+0xe00&&spectrum.allocationWords>=spectrum.producedWords);
 c::Metadata metadata;assert(c::buildMetadata(read,state,*plan,metadata)==c::Status::applied&&m.x[0x5ff2e]==0x5fb90);m.apply(plan->writes);state=plan->manager;assert(m.x[0x5ff2e]==int(metadata.first)&&m.x[metadata.first]==1&&m.x[metadata.first+1]==int(metadata.allocationWords)&&m.x[metadata.first+2]==int(frameCount-1)&&m.x[0x5fba1]==int(metadata.first+45));
 // Restoring scratch queues a real large free. It does not manufacture an
 // interrupt/completion or prematurely increase the allocator's free total.
 for(unsigned at=0x200;at<0xa00;++at){m.x[at]=42;m.y[at]=-42;}const auto beforeRestore=state.free.total;
 assert(c::restoreWorkspace(read,state,*plan)==c::Status::applied&&plan->manager.free.total==beforeRestore&&plan->manager.dma.token()&&plan->manager.dma.pendingBlock==saved);m.apply(plan->writes);state=plan->manager;
 for(unsigned i=0;i<lowX.size();++i){assert(m.x[0x200+i]==lowX[i]);if(i<0x400||i>=0x600)assert(m.y[0x200+i]==lowY[i]);}
 assert(m.x[0x53b09]==int(saved)&&m.x[0x53b0b]==int(saved));
 // AgeCursor admits real resource-service events between rows. With no
 // completion event, queued allocations remain queued and the token survives.
 m.x[metadata.first]=2;m.x[0x5fbd1]=1;
 c::AgeCursor cursor;assert(c::beginAge(read,*writes,cursor)==c::Status::applied&&!cursor.complete);m.apply(*writes);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<100;++i){c::AgeCursor next;assert(c::ageEntry(read,state,cursor,*plan,next)==c::Status::applied);m.apply(plan->writes);state=plan->manager;cursor=next;}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&cursor.complete&&m.x[0x5ff2e]==0&&state.dma.pendingBlock==saved&&m.x[saved+1]==int(metadata.first));
 assert(c::ageEntry(read,state,cursor,*plan,cursor)==c::Status::invalidInput);
 // Packed sign pairs have equal squared magnitude; amplitude and packed data
 // still discriminate. The source prefetch must read staged overlapping data.
 Memory a,b;synthetic(a);synthetic(b);auto sa=manager(a),sb=manager(b);a.x[0x5fb9e]=b.x[0x5fb9e]=3;a.x[0x5fba4]=b.x[0x5fba4]=3;a.x[0x5fba7]=3000000;b.x[0x5fba7]=-3000000;a.x[0x5fba2]=b.x[0x5fba2]=0x68004;
 const auto ra=[&](c::Space s,unsigned at)noexcept{return a.read(s,at);};const auto rb=[&](c::Space s,unsigned at)noexcept{return b.read(s,at);};c::Spectrum as,bs;assert(c::decodeSpectrum(ra,sa,*plan,as)==c::Status::applied&&c::decodeSpectrum(rb,sb,*copy,bs)==c::Status::applied);for(unsigned i=0;i<as.producedWords;++i)assert(c::staged(plan->writes,c::Space::x,as.first+i)==c::staged(copy->writes,c::Space::x,bs.first+i));b.x[0x5fba7]=1000000;assert(c::decodeSpectrum(rb,sb,*copy,bs)==c::Status::applied&&c::staged(plan->writes,c::Space::x,as.first)!=c::staged(copy->writes,c::Space::x,bs.first));
 std::cout<<(argc==1?"Synthetic contract fixture; ":"Authenticated packed/static resource fixture; ")<<"PASS cache lookup/pending, packed decode, original metadata/workspace/deferred release, explicit AgeCursor, copy/rollback/tail guards and zero processing allocations\n";
}
