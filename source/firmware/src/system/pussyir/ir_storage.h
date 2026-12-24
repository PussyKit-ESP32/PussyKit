#pragma once
#include "ir_model.h"
#include "../config_manager.h"
#include <memory>
namespace PussyIR {
struct Entry {std::string path,label,room;Category category=Category::Other;bool favorite=false;};
struct Remote:Entry {std::vector<ButtonRef> buttons;unsigned invalid=0;bool truncated=false;};
struct Filter {Category category=Category::Other;std::string brand,model;bool favorites=false;};
class Storage {
 struct Scan;std::unique_ptr<Scan> scan;std::string why,database="/infrared/database",remotes="/infrared/remote";
 bool owned(const std::string&)const;bool rewrite(const std::string&,const Signal*,int);
public:
 Storage();~Storage();void cancel();
 bool available();const std::string&error()const{return why;}const std::string&databasePath()const{return database;}const std::string&remotesPath()const{return remotes;}
 bool configurePaths(const std::string&,const std::string&);
 bool begin(bool databaseScan,const Filter&,unsigned skipMatches=0);bool step(std::vector<Entry>&,unsigned maximum=PageSize);bool scanning()const;uint32_t checked()const;unsigned skipped()const;
 bool index(const std::string&,Remote&);bool signal(const std::string&,uint32_t,Signal&);
 bool create(const std::string&name,const std::string&room,Category,const Signal*,const std::string&copyFrom,std::string&out);
 bool append(const std::string&,const Signal&);bool favorite(const std::string&,bool);
 bool move(const std::string&,const std::string&name,const std::string&room,Category,std::string&out);
 bool erase(const std::string&);
};
}
