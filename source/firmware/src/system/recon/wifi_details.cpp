#include "wifi_details.h"
#include <cstring>

namespace PussyRecon {
namespace {
uint16_t le16(const uint8_t*p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
uint16_t be16(const uint8_t*p){return uint16_t(p[0])<<8|p[1];}
void increment(uint8_t&v){if(v!=255)++v;}
bool oui(const uint8_t*p,bool wpa){return p[0]==0&&p[1]==(wpa?0x50:0x0f)&&p[2]==(wpa?0xf2:0xac);}
uint16_t cipher(const uint8_t*p,bool wpa,uint8_t&unknown){
 if(oui(p,wpa))switch(p[3]){
  case 0:return CipherUseGroup;case 1:return CipherWEP40;case 2:return CipherTKIP;
  case 4:return CipherCCMP128;case 5:return CipherWEP104;
  case 6:if(!wpa)return CipherBIPCMAC128;break;
  case 7:if(!wpa)return CipherNoGroupTraffic;break;
  case 8:if(!wpa)return CipherGCMP128;break;
  case 9:if(!wpa)return CipherGCMP256;break;
  case 10:if(!wpa)return CipherCCMP256;break;
  case 11:if(!wpa)return CipherBIPGMAC128;break;
  case 12:if(!wpa)return CipherBIPGMAC256;break;
  case 13:if(!wpa)return CipherBIPCMAC256;break;
 }
 increment(unknown);return CipherUnknown;
}
uint16_t akm(const uint8_t*p,bool wpa,uint8_t&unknown){
 if(oui(p,wpa))switch(p[3]){
  case 1:return AkmEnterprise;case 2:return AkmPSK;
  case 3:if(!wpa)return AkmFTEnterprise;break;
  case 4:if(!wpa)return AkmFTPSK;break;
  case 5:if(!wpa)return AkmEnterpriseSHA256;break;
  case 6:if(!wpa)return AkmPSKSHA256;break;
  case 8:if(!wpa)return AkmSAE;break;
  case 9:if(!wpa)return AkmFTSAE;break;
  case 11:if(!wpa)return AkmSuiteB;break;
  case 12:if(!wpa)return AkmSuiteB192;break;
  case 13:if(!wpa)return AkmFTSHA384;break;
  case 18:if(!wpa)return AkmOWE;break;
  case 24:if(!wpa)return AkmSAEExtended;break;
  case 25:if(!wpa)return AkmFTSAEExtended;break;
 }
 increment(unknown);return AkmUnknown;
}
struct Security {uint16_t group=0,pairwise=0,akms=0,management=0,caps=0;uint8_t unknown=0;bool hasCaps=false,hasManagement=false;};
bool security(const uint8_t*p,size_t n,bool wpa,Security&s,bool&version){
 if(n<2)return false;if(le16(p)!=1){version=true;return false;}
 size_t at=2;if(n-at<6)return false;s.group=cipher(p+at,wpa,s.unknown);at+=4;
 unsigned count=le16(p+at);at+=2;if(!count||count>(n-at)/4)return false;
 for(unsigned i=0;i<count;++i,at+=4)s.pairwise|=cipher(p+at,wpa,s.unknown);
 if(n-at<2)return false;count=le16(p+at);at+=2;if(!count||count>(n-at)/4)return false;
 for(unsigned i=0;i<count;++i,at+=4)s.akms|=akm(p+at,wpa,s.unknown);
 if(at==n)return true;if(n-at<2)return false;s.caps=le16(p+at);at+=2;s.hasCaps=true;
 if(wpa)return at==n;
 if(at==n)return true;if(n-at<2)return false;count=le16(p+at);at+=2;
 if(count>(n-at)/16)return false;at+=size_t(count)*16;
 if(at==n)return true;if(n-at!=4)return false;s.management=cipher(p+at,false,s.unknown);s.hasManagement=true;return true;
}
uint32_t hash(const uint8_t*p,size_t n){uint32_t h=2166136261u;for(size_t i=0;i<n;++i){h^=p[i];h*=16777619u;}return h;}
struct Seen {uint32_t hash=0;uint16_t length=0;bool present=false;};
bool duplicate(Seen&s,const uint8_t*p,size_t n,WifiDetails&o){uint32_t h=hash(p,n);if(s.present){o.issues|=IDuplicate;if(s.hash!=h||s.length!=n)o.issues|=IConflict;return true;}s={h,uint16_t(n),true};return false;}
constexpr uint32_t WpsKnown=KWPS|KWpsVersion|KWpsState|KWpsSelected|KWpsLocked|KWpsMethods;
bool wps(const uint8_t*p,size_t n,WifiDetails&o){
 if(!n)return false;WifiDetails s;uint32_t seen=0,invalid=0;size_t at=0;
 while(at<n){if(n-at<4)return false;uint16_t type=be16(p+at),length=be16(p+at+2);at+=4;if(length>n-at)return false;const uint8_t*v=p+at;uint32_t bit=0;
  switch(type){case 0x104a:bit=KWpsVersion;break;case 0x1044:bit=KWpsState;break;case 0x1041:bit=KWpsSelected;break;case 0x1057:bit=KWpsLocked;break;case 0x1008:bit=KWpsMethods;break;default:break;}
  if(bit){if(length!=(type==0x1008?2u:1u))return false;if((type==0x1041||type==0x1057)&&v[0]>1)return false;if(type==0x1044&&(v[0]!=1&&v[0]!=2))return false;
   if(seen&bit){s.issues|=IDuplicate;invalid|=bit;uint16_t prior=bit==KWpsVersion?s.wpsVersion:bit==KWpsState?s.wpsState:bit==KWpsSelected?s.wpsSelectedRegistrar:bit==KWpsLocked?s.wpsLocked:s.wpsMethods;uint16_t current=length==2?be16(v):v[0];if(prior!=current)s.issues|=IConflict;}
   else{seen|=bit;if(bit==KWpsVersion)s.wpsVersion=v[0];else if(bit==KWpsState)s.wpsState=v[0];else if(bit==KWpsSelected)s.wpsSelectedRegistrar=v[0];else if(bit==KWpsLocked)s.wpsLocked=v[0];else s.wpsMethods=be16(v);}
  }
  at+=length;
 }
 o.known|=KWPS|(seen&~invalid);o.issues|=s.issues;o.wpsVersion=s.wpsVersion;o.wpsState=s.wpsState;o.wpsSelectedRegistrar=s.wpsSelectedRegistrar;o.wpsLocked=s.wpsLocked;o.wpsMethods=s.wpsMethods;return true;
}
void rates(const uint8_t*p,size_t n,WifiDetails&o){
 static constexpr uint8_t codes[]={2,4,11,22,12,18,24,36,48,72,96,108};
 for(size_t i=0;i<n;++i){unsigned v=p[i]&0x7f;bool found=false;for(unsigned j=0;j<sizeof(codes);++j)if(v==codes[j]){o.rates|=uint16_t(1u<<j);found=true;break;}if(!found){increment(o.unknownRateCount);o.issues|=IUnknownRate;}}
}
uint32_t fieldMask(unsigned slot){static constexpr uint32_t masks[]={KSSID,KRSN|KPMF|KRSNManagement,KWPA,WpsKnown,KDS,KHTCaps,KHTOperation,KCountry,KBSSLoad,KRates,KRates};return masks[slot];}
}

bool parseWifiDetails(const uint8_t*p,size_t n,WifiDetails&o){
 o=WifiDetails{};if(!p||n<36){o.issues=ITruncated|IMalformed;return false;}
 if(n>4096||(p[0]&15)!=0||((p[0]>>4)!=8&&(p[0]>>4)!=5)||(p[1]&0x43)){o.issues=IMalformed;return false;}
 o.subtype=p[0]>>4;Seen seen[11]{};uint32_t invalid=0;o.known=KSSID;bool complete=true;size_t at=36;unsigned count=0;
 while(at<n){
  if(++count>256||n-at<2){o.issues|=ITruncated|IMalformed;complete=false;break;}
  uint8_t tag=p[at++],length=p[at++];const uint8_t*v=p+at;
  int slot=tag==0?0:tag==48?1:tag==3?4:tag==45?5:tag==61?6:tag==7?7:tag==11?8:tag==1?9:tag==50?10:-1;
  bool wpa=false,wpsIE=false;
  if(tag==221&&length>=4&&n-at>=4&&v[0]==0&&v[1]==0x50&&v[2]==0xf2){wpa=v[3]==1;wpsIE=v[3]==4;if(wpa)slot=2;else if(wpsIE)slot=3;}
  if(length>n-at){o.issues|=ITruncated|IMalformed;if(slot==1)o.issues|=IRSNMalformed;else if(slot==2)o.issues|=IWPAMalformed;else if(slot==3)o.issues|=IWPSMalformed;else if(slot==5||slot==6)o.issues|=IHTMalformed;if(slot>=0)invalid|=fieldMask(unsigned(slot));complete=false;break;}
  at+=length;
  if(slot>=0&&duplicate(seen[slot],v,length,o)){invalid|=fieldMask(unsigned(slot));continue;}
  bool ok=true;
  if(tag==0){if(length>32)ok=false;else{o.ssid=length?SsidState::Present:SsidState::Empty;o.known|=KSSID;}}
  else if(tag==48||wpa){Security s;bool version=false;ok=security(v+(wpa?4:0),length-(wpa?4:0),wpa,s,version);if(!ok){o.issues|=wpa?IWPAMalformed:IRSNMalformed;if(version)o.issues|=IUnsupportedVersion;}else{for(unsigned i=0;i<s.unknown;++i)increment(o.unknownSuiteCount);if(s.unknown)o.issues|=IUnknownSuite;if(wpa){o.wpaGroup=s.group;o.wpaPairwise=s.pairwise;o.wpaAkm=s.akms;o.known|=KWPA;}else{o.rsnGroup=s.group;o.rsnPairwise=s.pairwise;o.rsnAkm=s.akms;o.known|=KRSN;if(s.hasCaps){o.pmfCapable=(s.caps&0x80)!=0;o.pmfRequired=(s.caps&0x40)!=0;o.known|=KPMF;if(o.pmfRequired&&!o.pmfCapable)o.issues|=IConflict;}if(s.hasManagement){o.rsnManagement=s.management;o.known|=KRSNManagement;}}}}
  else if(wpsIE){ok=wps(v+4,length-4,o);if(!ok)o.issues|=IWPSMalformed;}
  else if(tag==3){ok=length==1&&v[0]>=1&&v[0]<=14;if(ok){o.dsPrimary=v[0];o.known|=KDS;}}
  else if(tag==45){ok=length==26;if(ok){o.htCapability=le16(v);std::memcpy(o.htMcs,v+3,10);o.htMcs[9]&=0x1f;o.known|=KHTCaps;}else o.issues|=IHTMalformed;}
  else if(tag==61){
   unsigned secondary=length>1?v[1]&3:2;
   // HT is 2.4GHz channels1..13; channel14 is DSSS-only. Geometry is
   // independent of country permissions, which this parser cannot establish.
   ok=length==22&&v[0]>=1&&v[0]<=13&&secondary!=2;
   if(ok&&(v[1]&4)&&!secondary){ok=false;o.issues|=IConflict;}
   if(ok&&secondary){int secondaryChannel=int(v[0])+(secondary==1?4:-4);if(secondaryChannel<1||secondaryChannel>13){ok=false;o.issues|=IConflict;}}
   if(ok){o.htPrimary=v[0];o.htSecondary=uint8_t(secondary);o.widthMHz=(v[1]&4)?40:20;o.known|=KHTOperation;}else o.issues|=IHTMalformed;
  }
  else if(tag==7){ok=length>=3&&((length-3)%3==0||(length>=4&&(length-4)%3==0&&v[length-1]==0));if(ok)for(unsigned i=0;i<3;++i)if(v[i]<32||v[i]>126)ok=false;if(ok){std::memcpy(o.country,v,3);o.known|=KCountry;}}
  else if(tag==11){ok=length==5;if(ok){o.bssStations=le16(v);o.bssUtilization=v[2];o.bssAdmission=le16(v+3);o.known|=KBSSLoad;}}
  else if(tag==1||tag==50){ok=length>=1&&(tag!=1||length<=8);if(ok){rates(v,length,o);o.known|=KRates;}}
  if(!ok){o.issues|=IMalformed;if(slot>=0)invalid|=fieldMask(unsigned(slot));}
 }
 o.known&=~invalid;
 if(!complete&&o.ssid==SsidState::Missing)o.known&=~KSSID;
 if((o.known&(KDS|KHTOperation))==(KDS|KHTOperation)&&o.dsPrimary!=o.htPrimary)o.issues|=IConflict;
 if((o.known&(KHTCaps|KHTOperation))==(KHTCaps|KHTOperation)&&o.widthMHz==40&&!(o.htCapability&2))o.issues|=IConflict;
 return true;
}
const char*ssidStateName(SsidState state){return state==SsidState::Empty?"Empty SSID":state==SsidState::Present?"Present":"Missing / unknown";}
const char*secondaryChannelName(uint8_t s){return s==0?"None":s==1?"Above":s==3?"Below":"Unknown";}
}
