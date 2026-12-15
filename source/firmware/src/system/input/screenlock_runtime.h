#pragma once
#include "screenlock_policy.h"
namespace PussyKit {
// Shared button, touch and SDK gate. Arbitrary external direct GPIO bypasses it.
class ScreenlockRuntime {
public:
 void enable(bool value){if(value==enabled_)return;enabled_=value;policy.reset();blocked_=value;touchHeld_=false;action_=ScreenlockPolicy::Action::None;}
 void update(uint32_t now,bool a,bool b,bool other){
  action_=ScreenlockPolicy::Action::None;usedA_=usedB_=false;
  if(!enabled_)return;
  auto result=policy.update(now,a,b,other||touchHeld_);action_=result.action;blocked_=result.blockInput;
 }
 bool enabled()const{return enabled_;}
 bool locked()const{return enabled_&&policy.locked();}
 bool blocked()const{return enabled_&&blocked_;}
 bool actionsAllowed()const{return !blocked()||face(false)||face(true);}
 bool touch(bool held){touchHeld_=held;return !blocked();}
 bool face(bool b)const{return enabled_&&action_==(b?ScreenlockPolicy::Action::B:ScreenlockPolicy::Action::A);}
 bool press(bool b){bool&used=b?usedB_:usedA_;if(!face(b)||used)return false;used=true;return true;}
 bool longB()const{return enabled_&&action_==ScreenlockPolicy::Action::LongB;}
 void discard(){if(enabled_){policy.discardPending();blocked_=true;action_=ScreenlockPolicy::Action::None;}}
private:
 ScreenlockPolicy policy;bool enabled_=false,blocked_=false,touchHeld_=false,usedA_=false,usedB_=false;
 ScreenlockPolicy::Action action_=ScreenlockPolicy::Action::None;
};
inline ScreenlockRuntime& screenlock(){static ScreenlockRuntime runtime;return runtime;}
}
