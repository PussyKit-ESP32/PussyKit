#pragma once
#include "ink_ipp.h"
#include <array>
namespace PussyInk {
constexpr unsigned DiscoveryLimit=16,ProbeLimit=900;
constexpr uint16_t DiscoveryPorts[3]={9100,631,515};
enum ServiceBits:uint8_t {ServiceIpp=1,ServiceIpps=2,ServiceLpr=4,ServiceRaw=8};
inline std::string serviceNames(uint8_t bits){std::string s;const char*names[]={"_ipp","_ipps","_printer","_pdl-datastream"};for(unsigned i=0;i<4;++i)if(bits&(1u<<i)){if(!s.empty())s+=",";s+=names[i];}return s.empty()?"none":s;}
inline std::string ipv4(uint32_t ip){char b[20];snprintf(b,sizeof(b),"%u.%u.%u.%u",unsigned(ip>>24),unsigned((ip>>16)&255),unsigned((ip>>8)&255),unsigned(ip&255));return b;}
inline bool parseLocalIp(const std::string&s,const Binding&b,uint32_t&ip){if(s.empty()||s.size()>15)return false;ip=0;size_t p=0;for(unsigned i=0;i<4;++i){size_t start=p;unsigned n=0;while(p<s.size()&&s[p]>='0'&&s[p]<='9'){n=n*10+s[p++]-'0';if(n>255||p-start>3)return false;}if(p==start||p-start>1&&s[start]=='0')return false;ip=(ip<<8)|n;if(i<3){if(p==s.size()||s[p++]!='.')return false;}else if(p!=s.size())return false;}return target(b,ip);}
inline std::string jsonString(const std::string&s){std::string out="\"";for(unsigned char c:s){if(c=='"'||c=='\\')out+='\\';out+=c>=32&&c<127?char(c):'?';}return out+'"';}
inline int portIndex(unsigned port){for(int i=0;i<3;++i)if(DiscoveryPorts[i]==port)return i;return -1;}
struct PortResult {bool tested=false,open=false;uint16_t ms=0;};
struct ServiceEndpoint {uint16_t port=0;std::string path;bool secure=false;};
struct DiscoveredPrinter {
 uint32_t ip=0,alias=0;uint8_t services=0;std::array<PortResult,3> ports{};
 ServiceEndpoint ipp;std::array<uint16_t,4> advertisedPorts{};std::string name,uuid,rawFormats;IppCaps caps;
 bool ippVerified=false,anyEndpointOpen=false;Pdl rawPdl=Pdl::Unknown;bool manual=false;
 bool reachable()const{if(anyEndpointOpen)return true;for(const auto&p:ports)if(p.open)return true;return false;}
 bool tested()const{for(const auto&p:ports)if(p.tested)return true;return false;}
 const char*status()const{return ippVerified?"VERIFIED":reachable()?"REACHABLE":tested()?"UNREACHABLE":"UNKNOWN";}
 const char*rawEvidence()const{return ports[0].open&&(services&ServiceRaw)?"RAW advertised + reachable":"RAW not verified";}
 const char*lprEvidence()const{return ports[2].open&&(services&ServiceLpr)?"LPD advertised + reachable; not verified":"LPD not verified";}
 Pdl printable()const{return ippVerified&&caps.ready()?Pdl::Pwg:ports[0].open&&(services&ServiceRaw)&&(rawPdl==Pdl::PostScript||rawPdl==Pdl::Pcl5)?rawPdl:Pdl::Unknown;}
};
struct ProbeResult {uint32_t ip=0;uint16_t port=0,ms=0;bool open=false;};
struct DiscoveryDiagnostics {
 uint32_t ip=0,mask=0,first=0,last=0,started=0,elapsed=0,heapStart=0,heapMin=0,largestMin=0;
 unsigned hosts=0,planned=0,probes=0,ippAttempts=0,ippVerified=0,ippFailures=0,dropped=0,mdnsRejected=0,lastIppStatus=65535;
 std::array<unsigned,3> attempts{},opened{};std::array<int,4> mdnsError{{0,0,0,0}};std::array<unsigned,4> mdnsAnswers{};std::array<bool,4> mdnsAttempted{};
 bool active=false,stopped=false,deadline=false,networkChanged=false;std::string phase="IDLE",lastIppError="NONE";
 std::array<ProbeResult,ProbeLimit> trace{};unsigned traceCount=0;
 void reset(){ip=mask=first=last=started=elapsed=heapStart=heapMin=largestMin=0;hosts=planned=probes=ippAttempts=ippVerified=ippFailures=dropped=mdnsRejected=0;lastIppStatus=65535;attempts.fill(0);opened.fill(0);mdnsError.fill(0);mdnsAnswers.fill(0);mdnsAttempted.fill(false);active=stopped=deadline=networkChanged=false;phase="IDLE";lastIppError="NONE";traceCount=0;}
 void probe(uint32_t host,uint16_t port,bool open,unsigned ms){++probes;int i=portIndex(port);if(i>=0){++attempts[i];if(open)++opened[i];}if(traceCount<trace.size())trace[traceCount++]={host,port,uint16_t(std::min(ms,65535u)),open};else ++dropped;}
};
struct DiscoveryTable {
 std::array<DiscoveredPrinter,DiscoveryLimit> rows{};unsigned count=0;
 void reset(){for(auto&r:rows)r=DiscoveredPrinter{};count=0;}
 int find(uint32_t ip)const{for(unsigned i=0;i<count;++i)if(rows[i].ip==ip||rows[i].alias==ip)return int(i);return -1;}
 int add(uint32_t ip){int at=find(ip);if(at>=0)return at;if(count==rows.size())return -1;rows[count]=DiscoveredPrinter{};rows[count].ip=ip;return int(count++);}
 void port(uint32_t ip,unsigned port,bool open,unsigned ms){int at=find(ip);if(at<0&&open)at=add(ip);int index=portIndex(port);if(at>=0){rows[at].anyEndpointOpen|=open;if(index>=0)rows[at].ports[index]={true,open,uint16_t(std::min(ms,65535u))};}}
 // Merge only a verified UUID, never a shared friendly name. Keep the primary address stable.
 void identify(unsigned at,const IppCaps&caps){if(at>=count)return;auto&r=rows[at];r.caps=caps;r.ippVerified=true;r.name=caps.model;r.uuid=caps.uuid;}
 bool mergeIdentity(unsigned at){if(at>=count||!rows[at].ippVerified||rows[at].uuid.empty())return false;for(unsigned i=0;i<at;++i)if(rows[i].ippVerified&&rows[i].uuid==rows[at].uuid){rows[i].alias=rows[at].ip;for(unsigned j=at+1;j<count;++j)rows[j-1]=std::move(rows[j]);rows[--count]=DiscoveredPrinter{};return true;}return false;}
};
inline std::string printerJson(const DiscoveredPrinter&r){
 std::string out="{\"ip\":"+jsonString(ipv4(r.ip))+",\"alias\":"+jsonString(r.alias?ipv4(r.alias):"")+",\"name\":"+jsonString(r.name)+",\"uuid\":"+jsonString(r.uuid)+",\"status\":"+jsonString(r.status())+",\"services\":"+jsonString(serviceNames(r.services))+",\"ipp_verified\":"+(r.ippVerified?"true":"false")+",\"ipp_port\":"+std::to_string(r.ipp.port)+",\"ipp_path\":"+jsonString(r.ipp.path)+",\"raw_evidence\":"+jsonString(r.rawEvidence())+",\"lpd_evidence\":"+jsonString(r.lprEvidence())+",\"formats\":"+jsonString(r.caps.formats.empty()?r.rawFormats:r.caps.formats)+",\"advertised_ports\":[";
 for(unsigned p=0;p<4;++p){if(p)out+=",";out+=std::to_string(r.advertisedPorts[p]);}out+="],\"ports\":[";
 for(unsigned p=0;p<3;++p){if(p)out+=",";out+="{\"port\":"+std::to_string(DiscoveryPorts[p])+",\"tested\":"+(r.ports[p].tested?"true":"false")+",\"open\":"+(r.ports[p].open?"true":"false")+",\"ms\":"+std::to_string(r.ports[p].ms)+"}";}return out+"]}";
}
inline std::string diagnosticJson(const DiscoveryDiagnostics&d){
 std::string out="{\"ip\":"+jsonString(ipv4(d.ip))+",\"mask\":"+jsonString(ipv4(d.mask))+",\"first\":"+jsonString(ipv4(d.first))+",\"last\":"+jsonString(ipv4(d.last))+",\"phase\":"+jsonString(d.phase)+",\"active\":"+(d.active?"true":"false")+",\"stopped\":"+(d.stopped?"true":"false")+",\"deadline\":"+(d.deadline?"true":"false")+",\"network_changed\":"+(d.networkChanged?"true":"false")+",\"hosts\":"+std::to_string(d.hosts)+",\"planned\":"+std::to_string(d.planned)+",\"elapsed_ms\":"+std::to_string(d.elapsed)+",\"heap_start\":"+std::to_string(d.heapStart)+",\"heap_min\":"+std::to_string(d.heapMin)+",\"largest_min\":"+std::to_string(d.largestMin)+",\"ipp_attempts\":"+std::to_string(d.ippAttempts)+",\"ipp_verified\":"+std::to_string(d.ippVerified)+",\"ipp_failures\":"+std::to_string(d.ippFailures)+",\"ipp_error\":"+jsonString(d.lastIppError)+",\"ipp_status\":"+std::to_string(d.lastIppStatus)+",\"dropped\":"+std::to_string(d.dropped)+",\"mdns_rejected\":"+std::to_string(d.mdnsRejected)+",\"tcp\":[";
 for(unsigned p=0;p<3;++p){if(p)out+=",";out+="["+std::to_string(DiscoveryPorts[p])+","+std::to_string(d.attempts[p])+","+std::to_string(d.opened[p])+"]";}out+="],\"mdns\":[";
 for(unsigned p=0;p<4;++p){if(p)out+=",";out+="["+std::string(d.mdnsAttempted[p]?"true":"false")+","+std::to_string(d.mdnsError[p])+","+std::to_string(d.mdnsAnswers[p])+"]";}return out+"]}";
}
template<class Sink> bool discoveryWrite(const DiscoveryTable&t,const DiscoveryDiagnostics&d,bool csv,Sink put){
 if(csv){if(!put("ip,port,reachable,elapsed_ms\n"))return false;for(unsigned i=0;i<d.traceCount;++i){const auto&r=d.trace[i];if(!put(ipv4(r.ip)+","+std::to_string(r.port)+","+(r.open?"true":"false")+","+std::to_string(r.ms)+"\n"))return false;}return true;}
 if(!put("{\"diagnostics\":"+diagnosticJson(d)+",\"printers\":["))return false;for(unsigned i=0;i<t.count;++i){if(i&&!put(","))return false;if(!put(printerJson(t.rows[i])))return false;}
 if(!put("],\"probes\":["))return false;for(unsigned i=0;i<d.traceCount;++i){if(i&&!put(","))return false;const auto&r=d.trace[i];if(!put("["+std::to_string(r.ip)+","+std::to_string(r.port)+","+(r.open?"1":"0")+","+std::to_string(r.ms)+"]"))return false;}return put("]}");
}
inline std::string discoveryExport(const DiscoveryTable&t,const DiscoveryDiagnostics&d,bool csv){std::string out;discoveryWrite(t,d,csv,[&](const std::string&chunk){out+=chunk;return true;});return out;}
}
