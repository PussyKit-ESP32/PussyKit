#include "ir_storage.h"
#include "../recon/sd_ownership.h"
#include "../usb_msc.h"
#include <SD_MMC.h>
#include <algorithm>
namespace PussyIR {
namespace {
class SDReader:public Reader {
 File f;bool failed=false;
public:explicit SDReader(File value):f(value){}
 bool line(std::string&s,uint32_t&at)override{if(!f||!f.available()||failed)return false;at=f.position();s.clear();while(f.available()){int c=f.read();if(c<0){failed=true;return false;}if(c=='\n')break;if(c==0||s.size()>=16384){failed=true;return false;}s+=char(c);}return true;}
 bool bad()const override{return failed;}
};
bool isIR(const std::string&s){return s.size()>3&&lower(s.substr(s.size()-3))==".ir";}
bool prefix(const std::string&p,const std::string&root){return p.size()>root.size()&&p.compare(0,root.size(),root)==0&&p[root.size()]=='/';}
bool mkdirs(const std::string&p){size_t at=1;while(at<=p.size()){auto end=p.find('/',at);if(end==p.npos)end=p.size();auto part=p.substr(0,end);if(!SD_MMC.exists(part.c_str())&&!SD_MMC.mkdir(part.c_str()))return false;at=end+1;}return true;}
bool writeBytes(File&f,const std::string&s){return f.write(reinterpret_cast<const uint8_t*>(s.data()),s.size())==s.size()&&!f.getWriteError();}
bool copyFile(File&from,File&to){uint8_t b[256];unsigned total=0;while(from.available()){size_t n=from.read(b,sizeof(b));if(!n||total+n>MaxFile||to.write(b,n)!=n)return false;total+=n;}return !to.getWriteError();}
Entry describe(const std::string&p,const std::string&root){Entry e;e.path=p;e.label=baseName(p);e.category=categoryFor(p);if(prefix(p,root)){auto rest=p.substr(root.size()+1);auto slash=rest.find('/');if(slash!=rest.npos)e.room=rest.substr(0,slash);}File f=SD_MMC.open(p.c_str(),FILE_READ);std::string h;for(unsigned i=0;f&&f.available()&&i<768;++i){int c=f.read();if(c<0)break;h+=char(c);}e.favorite=h.find("# PussyIR favorite: 1")!=h.npos;return e;}
bool commit(const std::string&p,bool existed){std::string tmp=p+".pending",old=p+".previous";if(existed&&!SD_MMC.rename(p.c_str(),old.c_str()))return false;if(!SD_MMC.rename(tmp.c_str(),p.c_str())){if(existed)SD_MMC.rename(old.c_str(),p.c_str());return false;}if(existed)SD_MMC.remove(old.c_str());return true;}
}
struct Storage::Scan {
 struct Node{File dir;std::string path;};std::vector<Node> stack;Filter filter;bool db=false,held=false,legacy=false,done=false;uint32_t count=0;unsigned skips=0,skipMatches=0;std::string primary;
 ~Scan(){stack.clear();if(held)PussyRecon::releaseSD(this);}
};
Storage::Storage()=default;Storage::~Storage(){cancel();}void Storage::cancel(){scan.reset();}
bool Storage::available(){if(usb_msc_is_active()){why="USB SD owns the card";return false;}if(SD_MMC.cardType()==CARD_NONE){why="SD card required";return false;}return true;}
bool Storage::configurePaths(const std::string&db,const std::string&saved){if(db=="/"||saved=="/"||!safePath(db)||!safePath(saved)||db==saved||prefix(db,saved)||prefix(saved,db)||PKConfig::privatePath(db)||PKConfig::privatePath(saved)){why="Invalid overlapping IR data paths";return false;}database=db;remotes=saved;return true;}
bool Storage::owned(const std::string&p)const{return safePath(p)&&isIR(p)&&!PKConfig::privatePath(p)&&(prefix(p,remotes)||(prefix(p,"/infrared")&&!prefix(p,database)&&!prefix(p,"/infrared/universal")&&!prefix(p,"/infrared/assets")));}
bool Storage::begin(bool db,const Filter&filter,unsigned skipMatches){cancel();why.clear();if(!available())return false;scan.reset(new Scan);scan->held=PussyRecon::acquireSD(scan.get());if(!scan->held){why="SD card busy";cancel();return false;}scan->filter=filter;scan->skipMatches=skipMatches;scan->db=db;scan->primary=db?database:remotes;
 auto path=scan->primary;File dir=SD_MMC.open(path.c_str(),FILE_READ);if(dir&&dir.isDirectory())scan->stack.push_back({dir,path});
 if(scan->stack.empty()&&db){why="Copy Flipper-IRDB folders to "+database;cancel();return false;}
 return true;
}
bool Storage::scanning()const{return scan&&!scan->done;}
uint32_t Storage::checked()const{return scan?scan->count:0;}unsigned Storage::skipped()const{return scan?scan->skips:0;}
bool Storage::step(std::vector<Entry>&out,unsigned maximum){if(!scan||scan->done)return false;if(!available()){cancel();return false;}auto&sc=*scan;
 for(unsigned budget=0;budget<24&&out.size()<maximum;++budget){
  if(sc.stack.empty()){
   if(!sc.db&&!sc.legacy&&sc.primary!="/infrared"){sc.legacy=true;File d=SD_MMC.open("/infrared",FILE_READ);if(d&&d.isDirectory()){sc.stack.push_back({d,"/infrared"});continue;}}
   sc.done=true;if(sc.held){PussyRecon::releaseSD(&sc);sc.held=false;}return false;
  }
  auto&node=sc.stack.back();File f=node.dir.openNextFile();if(!f){sc.stack.pop_back();continue;}++sc.count;
  std::string n=f.name();auto slash=n.find_last_of('/');n=n.substr(slash==n.npos?0:slash+1);if(n.empty()||n[0]=='.')continue;std::string path=node.path+"/"+n;
  if(!safePath(path)){++sc.skips;continue;}
  if(f.isDirectory()){if(sc.stack.size()>=10){++sc.skips;continue;}if(sc.legacy&&(path==remotes||path==database||path=="/infrared/universal"||path=="/infrared/assets"))continue;sc.stack.push_back({f,path});continue;}
  if(!isIR(path)||!matches(path,sc.filter.category,sc.filter.brand,sc.filter.model))continue;
  Entry e=describe(path,remotes);if(sc.filter.favorites&&!e.favorite)continue;if(sc.skipMatches){--sc.skipMatches;continue;}out.push_back(std::move(e));
 }
 return !sc.done;
}
bool Storage::index(const std::string&p,Remote&r){why.clear();if(!available()||!safePath(p)||!isIR(p))return false;std::unique_ptr<PussyRecon::SDLease> lease;if(!scan||!scan->held){lease.reset(new PussyRecon::SDLease(this));if(!*lease){why="SD card busy";return false;}}File f=SD_MMC.open(p.c_str(),FILE_READ);if(!f||f.isDirectory()||f.size()>MaxFile){why="Missing or oversized IR file";return false;}
 Remote next;static_cast<Entry&>(next)=describe(p,remotes);SDReader reader(f);Parser parser(reader);Signal signal;uint32_t at;
 while(next.buttons.size()<MaxButtons){auto result=parser.next(signal,at);if(result==ReadResult::End)break;if(result==ReadResult::Invalid){++next.invalid;why=parser.error();continue;}next.buttons.push_back({signal.name,at,signal.protocol,signal.raw,signal.native,true});}
 next.truncated=next.buttons.size()==MaxButtons&&f.available();if(next.buttons.empty()){if(why.empty())why="No valid IR signals";return false;}r=std::move(next);return true;
}
bool Storage::signal(const std::string&p,uint32_t at,Signal&s){if(!available()||!safePath(p)||!isIR(p))return false;std::unique_ptr<PussyRecon::SDLease> lease;if(!scan||!scan->held){lease.reset(new PussyRecon::SDLease(this));if(!*lease){why="SD busy";return false;}}File f=SD_MMC.open(p.c_str(),FILE_READ);if(!f||f.size()>MaxFile||at>=f.size()||!f.seek(at)){why="Signal file unavailable";return false;}SDReader reader(f);Parser parser(reader,true);uint32_t start;auto result=parser.next(s,start);if(result!=ReadResult::Record){why=parser.error();return false;}return true;}
bool Storage::create(const std::string&name,const std::string&room,Category category,const Signal*signal,const std::string&copyFrom,std::string&out){cancel();why.clear();auto file=slug(name),folder=slug(room);if(file.empty()||folder.empty()||(!signal&&copyFrom.empty())||(signal&&!validate(*signal).empty())){why="Name, room or signal invalid";return false;}if(!available())return false;PussyRecon::SDLease lease(this);if(!lease){why="SD busy";return false;}
 auto dir=remotes+"/"+folder+"/"+lower(categoryName(category));auto path=dir+"/"+file+".ir";if(!safePath(path)||SD_MMC.exists(path.c_str())||SD_MMC.exists((path+".pending").c_str())||SD_MMC.exists((path+".previous").c_str())){why="Name exists or recovery file present";return false;}if(!mkdirs(dir)){why="Cannot create room/category";return false;}
 File target=SD_MMC.open((path+".pending").c_str(),FILE_WRITE);if(!target){why="Cannot create remote";return false;}bool ok=false;
 if(signal)ok=writeBytes(target,"Filetype: IR signals file\nVersion: 1\n# PussyIR favorite: 0\n"+serialize(*signal));
 else if(safePath(copyFrom)&&isIR(copyFrom)){File source=SD_MMC.open(copyFrom.c_str(),FILE_READ);if(source&&!source.isDirectory()&&source.size()<=MaxFile)ok=copyFile(source,target);}
 target.flush();ok=ok&&!target.getWriteError()&&target.size()<=MaxFile;target.close();if(!ok){SD_MMC.remove((path+".pending").c_str());why="SD write failed; original retained";return false;}if(!commit(path,false)){why="Commit failed; pending file retained";return false;}out=path;return true;
}
bool Storage::rewrite(const std::string&p,const Signal*signal,int favoriteValue){cancel();why.clear();if(!owned(p)||!available()){why="Not a personal remote";return false;}if(signal&&!validate(*signal).empty()){why="Invalid signal";return false;}PussyRecon::SDLease lease(this);if(!lease){why="SD busy";return false;}
 if(SD_MMC.exists((p+".pending").c_str())||SD_MMC.exists((p+".previous").c_str())){why="Resolve existing SD recovery files first";return false;}File source=SD_MMC.open(p.c_str(),FILE_READ);if(!source||source.size()>MaxFile){why="Remote unavailable";return false;}File target=SD_MMC.open((p+".pending").c_str(),FILE_WRITE);if(!target){why="Cannot create pending file";return false;}bool ok=true;
 if(favoriteValue<0)ok=copyFile(source,target);
 else {SDReader reader(source);std::string line;uint32_t at;bool inserted=false;unsigned written=0;while(reader.line(line,at)){if(line.rfind("# PussyIR favorite:",0)==0)continue;auto row=line+"\n";written+=row.size();if(written>MaxFile||!writeBytes(target,row)){ok=false;break;}if(!inserted&&trim(line)=="Version: 1"){ok=writeBytes(target,std::string("# PussyIR favorite: ")+(favoriteValue?"1\n":"0\n"));inserted=true;if(!ok)break;}}ok=ok&&inserted&&!reader.bad();}
 if(signal&&ok){auto body=serialize(*signal);ok=target.size()+body.size()<=MaxFile&&writeBytes(target,"\n"+body);}
 source.close();target.flush();ok=ok&&!target.getWriteError()&&target.size()<=MaxFile;target.close();if(!ok){SD_MMC.remove((p+".pending").c_str());why="Write failed; original unchanged";return false;}if(!commit(p,true)){why="Commit failed; original or recovery files retained";return false;}return true;
}
bool Storage::append(const std::string&p,const Signal&s){Remote existing;if(!index(p,existing))return false;if(existing.truncated||existing.buttons.size()>=MaxButtons){why="Remote has reached its key limit";return false;}for(auto&b:existing.buttons)if(lower(b.name)==lower(s.name)){why="Button name exists; rename the learned button";return false;}return rewrite(p,&s,-1);}bool Storage::favorite(const std::string&p,bool value){return rewrite(p,nullptr,value?1:0);}
bool Storage::move(const std::string&p,const std::string&name,const std::string&room,Category category,std::string&out){cancel();auto n=slug(name),r=slug(room);if(!owned(p)||n.empty()||r.empty()||!available()){why="Invalid personal remote";return false;}PussyRecon::SDLease lease(this);if(!lease){why="SD busy";return false;}auto dir=remotes+"/"+r+"/"+lower(categoryName(category)),dest=dir+"/"+n+".ir";if(!safePath(dest)||!mkdirs(dir)||(dest!=p&&SD_MMC.exists(dest.c_str()))||SD_MMC.exists((p+".pending").c_str())||SD_MMC.exists((p+".previous").c_str())||(dest!=p&&!SD_MMC.rename(p.c_str(),dest.c_str()))){why="Move failed; destination exists or SD unavailable";return false;}out=dest;return true;}
bool Storage::erase(const std::string&p){cancel();if(!owned(p)||!available())return false;PussyRecon::SDLease lease(this);if(!lease){why="SD busy";return false;}if(!SD_MMC.remove(p.c_str())){why="Delete failed";return false;}return true;}
}
