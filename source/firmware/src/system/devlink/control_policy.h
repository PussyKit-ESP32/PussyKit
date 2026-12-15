#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace pkcontrol {
enum class Result {Ok,Duplicate,Denied,Expired,Invalid,Full,Sequence,Limit};
enum class Stage {Unknown,Queued,Running,Done,Cancelled};
struct Sample {uint8_t buttons=0;bool touch=false;int16_t x=0,y=0;};
struct Receipt {uint32_t id=0,queued=0,started=0,finished=0;Stage stage=Stage::Unknown;};
class Policy {
public:
 static constexpr unsigned QueueSize=8,HistorySize=16,MaxActions=180;
 void grant(uint32_t session,uint32_t now,uint32_t lease=120000);
 bool authorized(uint32_t session,uint32_t now);
 Result touch(uint32_t session,uint32_t id,int x,int y,int endX,int endY,uint32_t duration,uint32_t now);
 Result button(uint32_t session,uint32_t id,uint8_t mask,uint32_t duration,uint32_t now);
 void tick(uint32_t now);
 void cancel(uint32_t now);
 Sample sample()const{return sample_;}
 Receipt receipt(uint32_t id)const;
 bool busy()const{return count_||running_;}
 uint32_t session()const{return session_;}
private:
 struct Event {uint32_t id=0,duration=0;int16_t x=0,y=0,endX=0,endY=0;uint8_t mask=0;bool touch=false;};
 Event queue_[QueueSize]{},current_{};Receipt history_[HistorySize]{};Sample sample_{};
 uint32_t session_=0,granted_=0,lease_=0,lastId_=0,activeAt_=0,releasedAt_=0;
 unsigned count_=0,head_=0,historyIndex_=0,actions_=0;bool running_=false,gap_=false;
 Result enqueue(uint32_t session,uint32_t id,const Event& value,uint32_t now);
 Receipt* find(uint32_t id);
};
// Existing AI-Team Builder owns the method definitions in this bounded component.
inline void Policy::grant(uint32_t session,uint32_t now,uint32_t lease){
 cancel(now);
 for(unsigned i=0;i<HistorySize;++i) history_[i]=Receipt{};
 historyIndex_=0;
 session_=session?session:1;
 granted_=now;
 lease_=lease<1000?1000:(lease>300000?300000:lease);
 lastId_=0;
 actions_=0;
 activeAt_=0;
 releasedAt_=0;
 gap_=false;
}
inline bool Policy::authorized(uint32_t session,uint32_t now){
 if(session_&&uint32_t(now-granted_)>=lease_) cancel(now);
 return session!=0&&session==session_;
}
inline Result Policy::touch(uint32_t session,uint32_t id,int x,int y,int endX,int endY,uint32_t duration,uint32_t now){
 if(x<0||x>319||y<0||y>239||endX<0||endX>319||endY<0||endY>239||duration<120||duration>1200) return Result::Invalid;
 Event value{};
 value.id=id;
 value.duration=duration;
 value.x=static_cast<int16_t>(x);
 value.y=static_cast<int16_t>(y);
 value.endX=static_cast<int16_t>(endX);
 value.endY=static_cast<int16_t>(endY);
 value.touch=true;
 return enqueue(session,id,value,now);
}
inline Result Policy::button(uint32_t session,uint32_t id,uint8_t mask,uint32_t duration,uint32_t now){
 if(mask==0||mask>63||duration<120||duration>1800) return Result::Invalid;
 Event value{};
 value.id=id;
 value.duration=duration;
 value.mask=mask;
 return enqueue(session,id,value,now);
}
inline void Policy::tick(uint32_t now){
 if(!session_) return;
 if(uint32_t(now-granted_)>=lease_){
  cancel(now);
  return;
 }
 if(!running_){
  if(!count_||(gap_&&uint32_t(now-releasedAt_)<120)) return;
  current_=queue_[head_];
  queue_[head_]=Event{};
  head_=(head_+1)%QueueSize;
  --count_;
  running_=true;
  gap_=false;
  activeAt_=now;
  if(Receipt* entry=find(current_.id)){
   entry->stage=Stage::Running;
   entry->started=now;
  }
 }
 const uint32_t elapsed=uint32_t(now-activeAt_);
 if(elapsed>=current_.duration){
  if(current_.touch){
   sample_.x=current_.endX;
   sample_.y=current_.endY;
  }
  sample_.buttons=0;
  sample_.touch=false;
  if(Receipt* entry=find(current_.id)){
   if(entry->stage==Stage::Running){
    entry->stage=Stage::Done;
    entry->finished=now;
   }
  }
  running_=false;
  current_=Event{};
  releasedAt_=now;
  gap_=true;
  return;
 }
 sample_.buttons=current_.mask;
 sample_.touch=current_.touch;
 if(current_.touch){
  sample_.x=static_cast<int16_t>(current_.x+(static_cast<int32_t>(current_.endX)-current_.x)*static_cast<int32_t>(elapsed)/static_cast<int32_t>(current_.duration));
  sample_.y=static_cast<int16_t>(current_.y+(static_cast<int32_t>(current_.endY)-current_.y)*static_cast<int32_t>(elapsed)/static_cast<int32_t>(current_.duration));
 }
}
inline void Policy::cancel(uint32_t now){
 for(unsigned i=0;i<HistorySize;++i){
  if(history_[i].stage==Stage::Queued||history_[i].stage==Stage::Running){
   history_[i].stage=Stage::Cancelled;
   history_[i].finished=now;
  }
 }
 for(unsigned i=0;i<QueueSize;++i) queue_[i]=Event{};
 current_=Event{};
 sample_=Sample{};
 count_=0;
 head_=0;
 running_=false;
 session_=0;
 releasedAt_=now;
 gap_=true;
}
inline Receipt Policy::receipt(uint32_t id)const{
 if(id) for(unsigned i=0;i<HistorySize;++i) if(history_[i].id==id) return history_[i];
 return {};
}
inline Result Policy::enqueue(uint32_t session,uint32_t id,const Event& value,uint32_t now){
 if(!session_) return Result::Denied;
 if(uint32_t(now-granted_)>=lease_){
  cancel(now);
  return Result::Expired;
 }
 if(!session||session!=session_) return Result::Denied;
 if(!id) return Result::Sequence;
 if(find(id)) return Result::Duplicate;
 if(id<=lastId_) return Result::Sequence;
 if(actions_>=MaxActions) return Result::Limit;
 if(count_>=QueueSize) return Result::Full;
 queue_[(head_+count_)%QueueSize]=value;
 queue_[(head_+count_)%QueueSize].id=id;
 ++count_;
 Receipt entry{};
 entry.id=id;
 entry.queued=now;
 entry.stage=Stage::Queued;
 history_[historyIndex_]=entry;
 historyIndex_=(historyIndex_+1)%HistorySize;
 lastId_=id;
 ++actions_;
 return Result::Ok;
}
inline Receipt* Policy::find(uint32_t id){
 if(id) for(unsigned i=0;i<HistorySize;++i) if(history_[i].id==id) return &history_[i];
 return nullptr;
}
}
