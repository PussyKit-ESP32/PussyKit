#include "pussyir_app.h"
#include "ir_view.h"
#include "../../system/pussyir/ir_storage.h"
#include "../../system/pussyir/ir_device.h"
#include "../../system/devlink/control_runtime.h"
#include "../../system/input/screenlock_runtime.h"
#include <new>
#include <cstdio>
namespace MOONCAKE::APPS {
using namespace PussyIR;
struct PussyIRApp::State {
 enum Page{Home,Files,Filters,Search,RemotePage,Keys,Manage,Learn,Listening,Captured,Save,Types,Editing,DeleteConfirm,Options};
 enum Code{My=10,Find,NewLearn,Database,Favorites,Last,Type=30,Brand,Model,ScanNow,Run=40,Pause,Resume,TestCandidate,SaveProfile,NextCandidate,SaveOne,AutoLearn=50,RawLearn,TestCapture,RenameSignal,SaveCapture,EditName=60,EditRoom,EditType,Create,AddExisting,ManageName=70,ManageRoom,ManageType,FavToggle,Delete,DeleteYes,Interval=80,EditDone=500};
 enum Purpose{BrandField,ModelField,SignalField,NameField,RoomField,RenameField,MoveRoomField};
 View view;Storage store;Device ir;PKConfig::Document config;Remote remote;Signal signal;SearchCycle cycle;
 Page page=Home,previous=Home,typeReturn=Filters;Purpose purpose=NameField;
 Filter filter;std::vector<Entry>entries;unsigned batchStart=0,listPage=0,candidate=0,examined=0,keyPage=0,sent=0;
 bool databaseList=false,findList=false,favoriteList=false,pickExisting=false,tested=false,copyProfile=false,personal=false,rawLearning=false;
 std::string remoteName="Remote",room="Living Room",signalName="Power",candidatePath,lastPath,message;
 Category category=Category::TV;uint32_t listenStarted=0;unsigned interval=1500;
 State(){loadConfig();main();}
 ~State(){cycle.stop();store.cancel();ir.stop();}
 void loadConfig(){if(!PKConfig::ensureDevice(config)){message="No writable SD: learn/test available in RAM";return;}bool changed=false;for(auto row:{std::pair<const char*,const char*>{"database-path","/infrared/database"},{"remotes-path","/infrared/remote"},{"search-interval-ms","1500"}})if(config.value("PussyIR",row.first).empty()){if(config.set("PussyIR",row.first,row.second))changed=true;}if(changed&&!PKConfig::saveDevice(config))message="Cannot save IR defaults to /config.txt";auto db=config.value("PussyIR","database-path"),saved=config.value("PussyIR","remotes-path");if(db.empty())db="/infrared/database";if(saved.empty())saved="/infrared/remote";if(!store.configurePaths(db,saved))message=store.error();lastPath=config.value("PussyIR","last-remote");auto rate=config.value("PussyIR","search-interval-ms");unsigned n=rate.empty()?1500:unsigned(strtoul(rate.c_str(),nullptr,10));interval=std::max(500u,std::min(5000u,n));}
 bool setting(const char*key,const std::string&value){store.cancel();PKConfig::Document next;if(!PKConfig::loadDevice(next)||!next.set("PussyIR",key,value)||!PKConfig::saveDevice(next)){message="Cannot save central /config.txt";return false;}config=next;return true;}
 void cancel(){cycle.stop();store.cancel();ir.stopRx();}
 void main(){cancel();page=Home;view.list("PussyIR",{{My,"My Remotes","Room / device type"},{Find,"Find Remote","Search your equipment"},{NewLearn,"Learn Remote","Auto / RAW"},{Database,"IR Database","Offline Flipper .ir"},{Favorites,"Favorites","Saved remotes"},{Last,"Last Used Remote","Open directly"}},"Settings",true);view.message(message);message.clear();}
 void showFilters(){page=Filters;view.list("Find Remote",{{Type,"Type: "+categoryName(filter.category),""},{Brand,"Manufacturer: "+(filter.brand.empty()?std::string("Any"):filter.brand),""},{Model,"Model: "+(filter.model.empty()?std::string("Any"):filter.model),""},{ScanNow,"Find matching profiles","No transmission yet"}},"Home");view.message("Use only your own IR equipment.");}
 void files(bool db,bool favorites=false,bool find=false,bool pick=false){cancel();databaseList=db;favoriteList=favorites;findList=find;pickExisting=pick;batchStart=listPage=0;entries.clear();Filter f=db?filter:Filter{};f.favorites=favorites;if(!store.begin(db,f)){message=store.error();main();return;}page=Files;showFiles();}
 void showFiles(){page=Files;std::vector<Choice> choices;unsigned per=findList?4:5;if(findList)choices.push_back({Run,"Start controlled search","One frame per profile",!entries.empty()});for(unsigned i=listPage*per;i<entries.size()&&choices.size()<5;++i){auto&e=entries[i];choices.push_back({200+int(i),e.label,(e.favorite?"* ":"")+categoryName(e.category)+(e.room.empty()?"":" / "+e.room)});}view.list(pickExisting?"Add to remote":databaseList?"IR Database":favoriteList?"Favorites":"My Remotes",choices,"Next");scanMessage();}
 void scanMessage(){char text[100];snprintf(text,sizeof(text),"%lu checked | %u shown | %u skipped%s",(unsigned long)store.checked(),unsigned(entries.size()),store.skipped(),store.scanning()?" | scanning":"");view.message(entries.empty()&&!store.scanning()?"No matches. Check SD path and filters.":text);}
 void moreFiles(){unsigned per=findList?4:5;if((listPage+1)*per<entries.size()){++listPage;showFiles();return;}if(store.scanning()||entries.size()==PageSize){batchStart+=entries.size();entries.clear();listPage=0;if(!store.scanning()){Filter f=databaseList?filter:Filter{};f.favorites=favoriteList;store.begin(databaseList,f,batchStart);}showFiles();return;}files(databaseList,favoriteList,findList,pickExisting);}
 void load(const std::string&path,bool own){if(!store.index(path,remote)){view.message(store.error());return;}for(auto&b:remote.buttons)b.enabled=ir.supports(b);personal=own;keyPage=0;bool saved=true;if(own){lastPath=path;saved=setting("last-remote",path);}page=RemotePage;view.remote(remote.label,remote.category,remote.buttons);char status[100];snprintf(status,sizeof(status),"%u keys%s | %u malformed",unsigned(remote.buttons.size()),remote.truncated?" (bounded view)":"",remote.invalid);view.message(saved?std::string(status):message);}
 void keys(){page=Keys;std::vector<Choice> rows;for(unsigned i=keyPage*5;i<remote.buttons.size()&&rows.size()<5;++i){auto&b=remote.buttons[i];rows.push_back({1000+int(i),b.name,b.enabled?std::string():std::string("Unsupported protocol"),b.enabled});}view.list("All available keys",rows,"Next");}
 bool transmit(Signal&value){ir.stopRx();bool ok=ir.send(value);if(ok){++sent;tested=true;view.message("IR sent. Verify response on your appliance.");}else view.message(ir.error());return ok;}
 void sendKey(unsigned i){if(i>=remote.buttons.size()||!remote.buttons[i].enabled)return;if(!store.signal(remote.path,remote.buttons[i].offset,signal)){view.message(store.error());return;}tested=false;transmit(signal);}
 void manage(){page=Manage;if(personal)view.list("Remote Manager",{{ManageName,"Rename remote",remote.label},{ManageRoom,"Room",remote.room.empty()?"Unsorted":remote.room},{ManageType,"Device type",categoryName(remote.category)},{FavToggle,remote.favorite?"Remove favorite":"Add favorite",""},{Delete,"Delete remote","Confirmation required"}},"Keys");else view.list("Database profile",{{SaveProfile,"Save full profile","Keep all original .ir entries",tested},{SaveOne,"Save tested signal","Choose/test a key first",tested}},"Keys");}
 void learn(){cancel();page=Learn;view.list("Learn Remote",{{AutoLearn,"Auto detect","Recognized protocol / full AC state"},{RawLearn,"RAW capture","38 kHz / 33% assumed carrier"},{RenameSignal,"Button: "+signalName,"Use separate On and Off names"},{EditType,"Device type",categoryName(category)}},"Home");}
 void listen(bool raw){cancel();tested=false;rawLearning=raw;if(!ir.listen(raw)){view.message(ir.error());return;}page=Listening;listenStarted=millis();view.list(raw?"Learn RAW":"Learn / auto",{{0,"Point original remote at RX","Press one button briefly",false}},"Cancel");view.message("Waiting up to 15 seconds. B or STOP cancels.");}
 void captured(){page=Captured;std::string info=signal.raw?"RAW | assumed 38 kHz":signal.protocol+" | "+std::to_string(signal.bits)+" bits";view.list("Captured signal",{{TestCapture,"Test signal",info},{RenameSignal,"Name: "+signal.name,"Separate On / Off supported"},{SaveCapture,"Save tested signal","Confirm appliance response",tested},{AutoLearn,"Learn another","Auto detect"},{RawLearn,"Learn again as RAW",""}},"Home");if(!signal.state.empty())view.message("Full saved AC state. Actual device status is unknown.");else view.message(tested?"Sent; save if your appliance responded.":"Test once before saving.");}
 void save(bool profile){if(!tested){view.message("Test the signal/profile first.");return;}cycle.pause();ir.stopRx();copyProfile=profile;page=Save;view.list(profile?"Save remote profile":"Save learned button",{{EditName,"Remote: "+remoteName,""},{EditRoom,"Room: "+room,""},{EditType,"Type: "+categoryName(category),""},{Create,"Create remote","No overwrite"},{AddExisting,"Add to existing remote",profile?"Not available for whole-profile copy":"",!profile}},"Cancel");}
 void edit(Purpose field,const std::string&value,const std::string&title){purpose=field;previous=page;page=Editing;view.edit(title,value,EditDone);}
 void chooseType(Page back){typeReturn=back;page=Types;std::vector<Choice> rows;unsigned start=keyPage*5;for(unsigned i=start;i<7&&rows.size()<5;++i)rows.push_back({300+int(i),categoryName(Category(i)),""});view.list("Device type",rows,"Next types");}
 void moveRemote(const std::string&name,const std::string&newRoom,Category type){std::string path;if(!store.move(remote.path,name,newRoom,type,path)){view.message(store.error());return;}load(path,true);}
 void applyEdit(){auto value=trim(view.text());Page back=previous;
  if(purpose==BrandField)filter.brand=value;else if(purpose==ModelField)filter.model=value;
  else if(purpose==SignalField){if(value.empty()){view.message("Button name required");return;}signalName=value;signal.name=value;}
  else if(purpose==NameField)remoteName=value;else if(purpose==RoomField)room=value;
  else if(purpose==RenameField){moveRemote(value,remote.room.empty()?"Unsorted":remote.room,remote.category);return;}
  else if(purpose==MoveRoomField){moveRemote(remote.label,value,remote.category);return;}
  page=back;if(page==Filters)showFilters();else if(page==Learn)learn();else if(page==Captured)captured();else if(page==Save)save(copyProfile);else manage();
 }
 void showSearch(){page=Search;view.list("Controlled search",{{cycle.running()?Pause:Resume,cycle.running()?"Pause":"Resume","Stops after current frame"},{TestCandidate,"Test displayed signal","One deliberate resend",tested},{SaveProfile,"Save working profile","If your appliance responded",tested},{SaveOne,"Save working signal","If your appliance responded",tested},{NextCandidate,"Next candidate","No repeated automatic frame"}},"Stop search");char status[100];snprintf(status,sizeof(status),"%u sent | %u/32 profiles | %s",cycle.count(),examined,candidatePath.empty()?"Ready":baseName(candidatePath).c_str());view.message(status);}
 void startSearch(){if(entries.empty()){view.message("Wait for matching profiles");return;}candidate=examined=0;tested=false;candidatePath.clear();cycle.start(millis(),interval);showSearch();}
 void tickSearch(){if(!cycle.running()||!cycle.due(millis())||view.pressed())return;
  if(examined>=32||cycle.count()>=32){cycle.stop();showSearch();view.message("Bounded search complete. No automatic restart.");return;}
  if(candidate>=entries.size()){if(store.scanning()){entries.clear();candidate=0;store.step(entries);if(entries.empty()&&!store.scanning()){cycle.stop();showSearch();view.message("No more matching profiles");}return;}cycle.stop();showSearch();view.message("No more matching profiles");return;}
  auto entry=entries[candidate++];++examined;Remote found;if(!store.index(entry.path,found)){cycle.sent(millis());showSearch();view.message(store.error());return;}for(auto&b:found.buttons)b.enabled=ir.supports(b);
  int chosen=-1;for(unsigned i=0;i<found.buttons.size();++i)if(found.buttons[i].enabled&&(keyFor(found.buttons[i].name)==Key::Power||keyFor(found.buttons[i].name)==Key::On)){chosen=int(i);break;}
  if(chosen<0){cycle.sent(millis());showSearch();view.message("No supported Power/On key; open profile manually.");return;}
  auto&button=found.buttons[chosen];if(!cycle.admit(found.path,button.offset)){cycle.sent(millis());return;}remote=std::move(found);candidatePath=remote.path;category=remote.category;remoteName=remote.label;tested=false;
  if(store.signal(remote.path,button.offset,signal))transmit(signal);else view.message(store.error());cycle.sent(millis());showSearch();
 }
 void back(){if(page==Home)return;if(page==Editing){page=previous;if(page==Filters)showFilters();else if(page==Save)save(copyProfile);else if(page==Learn)learn();else if(page==Captured)captured();else manage();return;}if(page==Listening){ir.stopRx();learn();return;}if(page==Captured){learn();return;}if(page==Types){page=typeReturn;if(page==Filters)showFilters();else if(page==Save)save(copyProfile);else if(page==Learn)learn();else manage();return;}if(page==Manage||page==Keys||page==DeleteConfirm){page=RemotePage;view.remote(remote.label,remote.category,remote.buttons);return;}if(page==Save){if(!candidatePath.empty())showSearch();else captured();return;}if(page==Search){cycle.stop();page=Files;showFiles();return;}if(page==RemotePage){files(databaseList,favoriteList,findList);return;}main();}
 void options(){page=Options;view.list("PussyIR settings",{{0,"Central /config.txt","[PussyIR] section",false},{0,"DB: "+store.databasePath(),"",false},{0,"Saved: "+store.remotesPath(),"",false},{Interval,"Search spacing: "+std::to_string(interval)+" ms","Bounded: 32 profiles maximum"}},"Home");}
 void act(int code){
  if(code==View::Stop){cancel();main();view.message("IR stopped; receiver and search closed.");return;}
  if(code==View::Back){back();return;}
  if(code==View::More){if(page==Home){options();return;}if(page==Files){moreFiles();return;}if(page==RemotePage){manage();return;}if(page==Keys){if((keyPage+1)*5<remote.buttons.size()){++keyPage;keys();}else{keyPage=0;manage();}return;}if(page==Manage){keys();return;}if(page==Types){keyPage=keyPage?0:1;chooseType(typeReturn);return;}if(page==Listening){learn();return;}if(page==Search){cycle.stop();showSearch();return;}main();return;}
  if(code>=1000&&code<1000+int(MaxButtons)){sendKey(unsigned(code-1000));return;}
  if(code>=300&&code<307){auto type=Category(code-300);if(typeReturn==Filters){filter.category=type;showFilters();}else if(typeReturn==Manage)moveRemote(remote.label,remote.room.empty()?"Unsorted":remote.room,type);else{category=type;if(typeReturn==Learn)learn();else save(copyProfile);}return;}
  if(code>=200&&code<200+int(PageSize)){unsigned i=unsigned(code-200);if(i>=entries.size())return;auto entry=entries[i];if(pickExisting){if(!tested){view.message("Test the learned signal first");return;}if(!store.append(entry.path,signal)){view.message(store.error());return;}pickExisting=false;load(entry.path,true);return;}load(entry.path,!databaseList);return;}
  switch(code){
   case My:files(false);break;case Database:filter=Filter{};files(true);break;case Favorites:files(false,true);break;case Find:filter=Filter{};showFilters();break;
   case Last:if(lastPath.empty())view.message("No saved remote used yet");else load(lastPath,true);break;case NewLearn:learn();break;
   case Type:keyPage=0;chooseType(Filters);break;case Brand:edit(BrandField,filter.brand,"Manufacturer");break;case Model:edit(ModelField,filter.model,"Model");break;
   case ScanNow:files(true,false,true);break;case Run:startSearch();break;case Pause:cycle.pause();showSearch();break;case Resume:cycle.resume(millis());showSearch();break;
   case NextCandidate:cycle.resume(millis());break;
   case TestCandidate:cycle.pause();if(tested)transmit(signal);showSearch();break;
   case SaveProfile:category=remote.category;remoteName=remote.label;save(true);break;case SaveOne:save(false);break;
   case AutoLearn:listen(false);break;case RawLearn:listen(true);break;case TestCapture:transmit(signal);captured();break;
   case RenameSignal:edit(SignalField,signalName,"Button name");break;case SaveCapture:save(false);break;
   case EditName:edit(NameField,remoteName,"Remote name");break;case EditRoom:edit(RoomField,room,"Room");break;case EditType:keyPage=0;chooseType(page);break;
   case Create:{std::string path;if(store.create(remoteName,room,category,copyProfile?nullptr:&signal,copyProfile?remote.path:std::string(),path)){candidatePath.clear();load(path,true);}else view.message(store.error());break;}
   case AddExisting:files(false,false,false,true);break;
   case ManageName:edit(RenameField,remote.label,"Rename remote");break;case ManageRoom:edit(MoveRoomField,remote.room,"Move to room");break;
   case ManageType:keyPage=0;chooseType(Manage);break;
   case FavToggle:if(store.favorite(remote.path,!remote.favorite)){remote.favorite=!remote.favorite;manage();}else view.message(store.error());break;
   case Delete:page=DeleteConfirm;view.list("Delete personal remote?",{{DeleteYes,"Delete "+remote.label,"This cannot be undone"}},"Cancel");break;
   case DeleteYes:if(store.erase(remote.path)){if(lastPath==remote.path){lastPath.clear();setting("last-remote","");}files(false);}else view.message(store.error());break;
   case EditDone:applyEdit();break;
   case Interval:interval=interval>=3000?500:interval+500;setting("search-interval-ms",std::to_string(interval));options();break;
  }
 }
 void tick(){if(page==Files&&!view.pressed()&&store.scanning()&&entries.size()<PageSize){auto size=entries.size();store.step(entries);if(size!=entries.size())showFiles();else scanMessage();}else if(page==Listening){if(ir.receive(signal)){signal.name=signalName;tested=false;captured();}else if(millis()-listenStarted>=15000){ir.stopRx();learn();view.message("Receive timed out; no signal saved.");}else if(!ir.error().empty())view.message(ir.error());}else if(page==Search)tickSearch();}
};
void PussyIRApp::onOpen(){onClose();s=new(std::nothrow)State;pkcontrol::observer([](void*p){auto*self=static_cast<PussyIRApp*>(p);if(!self->s)return String("{\"app\":\"PussyIR\"}");char b[128];snprintf(b,sizeof(b),"{\"app\":\"PussyIR\",\"searching\":%s,\"receiving\":%s,\"sent\":%u}",self->s->cycle.running()?"true":"false",self->s->page==State::Listening?"true":"false",self->s->sent);return String(b);},[](void*p){auto*self=static_cast<PussyIRApp*>(p);if(self->s)self->s->cancel();},this);}
void PussyIRApp::onRunning(){if(!s){if(dev->button.B.pressed())close();lv_timer_handler();return;}s->view.acceptInput(PussyKit::screenlock().actionsAllowed());if(!PussyKit::screenlock().actionsAllowed()){lv_timer_handler();delay(2);return;}if(dev->button.Up.pressed())s->view.move(0,-1);if(dev->button.Down.pressed())s->view.move(0,1);if(dev->button.Left.pressed())s->view.move(-1,0);if(dev->button.Right.pressed())s->view.move(1,0);if(dev->button.A.pressed())s->view.activate();if(dev->button.B.pressed()){if(s->page==State::Home){close();return;}s->back();}int code=s->view.take();if(code)s->act(code);s->tick();lv_timer_handler();delay(2);}
void PussyIRApp::onClose(){pkcontrol::observer(nullptr,nullptr,nullptr);delete s;s=nullptr;}
}
