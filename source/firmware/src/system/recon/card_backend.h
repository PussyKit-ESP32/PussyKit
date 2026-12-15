#pragma once
#include "session_writer.h"
// File and SD_MMC are supplied by the platform or the connected host fixture.
namespace PussyRecon {
class CardBackend:public StorageBackend {
 File file;
 struct Retention {unsigned sessions;uint64_t bytes;};
 static Retention& retention(){
  static Retention settings{32,64ull*1024*1024};
  return settings;
 }
public:
 static bool configureRetention(unsigned sessions,uint64_t bytes){
  if(sessions<1||sessions>32||bytes<SessionWriter::Limit+4096||bytes>64ull*1024*1024)return false;
  retention()=Retention{sessions,bytes};
  return true;
 }
 static unsigned retentionSessions(){return retention().sessions;}
 static uint64_t retentionBytes(){return retention().bytes;}
 // Keep until explicit USB/PC archiving. Includes partial/unknown sessions.
 // Reserve one maximum recording plus manifests; stop instead of deleting.
 bool admitSession()override{
  constexpr uint64_t Reserve=SessionWriter::Limit+4096;
  const Retention limits=retention();
  const uint64_t budget=limits.bytes-Reserve;
  uint64_t bytes=0;unsigned sessions=0,entries=0;
  if(!SD_MMC.exists("/recon/sessions"))return true;
  File root=SD_MMC.open("/recon/sessions");if(!root||!root.isDirectory())return false;
  for(;;){File dir=root.openNextFile();if(!dir)break;
   if(++entries>128)return false;
   if(!dir.isDirectory()){const uint64_t size=dir.size();if(size>budget-bytes)return false;bytes+=size;continue;}
   if(++sessions>=limits.sessions)return false;
   unsigned files=0;
   for(;;){File item=dir.openNextFile();if(!item)break;
    if(++files>32||item.isDirectory())return false;
    const uint64_t size=item.size();if(size>budget-bytes)return false;bytes+=size;
   }
  }
  return true;
 }
 bool exists(const char*p)override{return SD_MMC.exists(p);}
 bool mkdir(const char*p)override{return SD_MMC.mkdir(p);}
 bool open(const char*p)override{close();if(SD_MMC.exists(p))return false;file=SD_MMC.open(p,FILE_WRITE);return bool(file);}
 size_t write(const uint8_t*p,size_t n)override{return file?file.write(p,n):0;}
 void close()override{if(file){file.flush();file.close();}}
 bool rename(const char*a,const char*b)override{return !SD_MMC.exists(b)&&SD_MMC.rename(a,b);}
};
}
