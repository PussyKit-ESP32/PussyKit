#pragma once
#include "portal_model.h"
#include <cstring>

namespace PussySnatcher {
enum class RiskLevel { Unknown, Info, Elevated, HighRisk, Confirmed };
inline const char* riskName(RiskLevel level){
    switch(level){
    case RiskLevel::Info:return "INFO";
    case RiskLevel::Elevated:return "ELEVATED";
    case RiskLevel::HighRisk:return "HIGH RISK";
    case RiskLevel::Confirmed:return "CONFIRMED";
    default:return "UNKNOWN";
    }
}
// A lab confirmation requires independent provenance, never just an HTTP form/IP.
inline RiskLevel assessRisk(bool complete,bool http,bool httpPassword,bool correlation,
                           const char* independentConfirmation=nullptr){
    if(independentConfirmation&&*independentConfirmation)return RiskLevel::Confirmed;
    if(httpPassword&&correlation)return RiskLevel::HighRisk;
    if(httpPassword)return RiskLevel::Elevated;
    if(http||correlation)return RiskLevel::Info;
    return complete?RiskLevel::Info:RiskLevel::Unknown;
}
struct InspectionResult {
    bool http=false,redirect=false,portal=false;
    const char* form="Unknown";
    std::string location;
};

// Advice only. Execution support and explicit approval are evaluated separately.
inline const char* inspectionRisk(bool open,bool http,const char* form,bool correlation=false){
    const auto risk=assessRisk(std::strcmp(form,"Unknown")!=0,http,
                              open&&http&&std::strcmp(form,"Yes")==0,correlation);
    if(risk==RiskLevel::HighRisk)return "Risk HIGH RISK: HTTP password exposure plus PussySense anomaly. Intent unknown. MEOW! SOMETHING'S PHISHY!";
    if(risk==RiskLevel::Elevated)return "Risk ELEVATED: Suspicious signals: open Wi-Fi + HTTP login; password lacks TLS. Intent unknown. MEOW! SOMETHING'S PHISHY!";
    return risk==RiskLevel::Info?"Risk INFO: network/HTTP indication. Intent unknown. No phishing proof.":"Risk UNKNOWN: insufficient evidence. Intent unknown.";
}

inline InspectionResult inspectResponse(const std::string& raw,bool complete){
    InspectionResult result;
    const auto split=raw.find("\r\n\r\n");
    const auto line=raw.find("\r\n");
    if(split==std::string::npos||line==std::string::npos||raw.compare(0,7,"HTTP/1.")||line<12
        ||raw[8]!=' '||!std::isdigit(static_cast<unsigned char>(raw[9]))
        ||!std::isdigit(static_cast<unsigned char>(raw[10]))||!std::isdigit(static_cast<unsigned char>(raw[11])))return result;
    const int code=(raw[9]-'0')*100+(raw[10]-'0')*10+raw[11]-'0';
    result.http=true;
    result.portal=code==511;
    bool html=false,identity=true;
    for(auto start=line+2;start<split;){
        const auto end=raw.find("\r\n",start);
        const auto colon=raw.find(':',start);
        if(colon<end){
            const auto key=lower(raw.substr(start,colon-start));
            const auto value=raw.find_first_not_of(" \t",colon+1);
            if(value<end){
                if(key=="location"&&code>=300&&code<400){
                    result.redirect=true;result.location=raw.substr(value,end-value);
                }
                if(key=="content-type")html=lower(raw.substr(value,end-value)).find("text/html")==0;
                if(key=="transfer-encoding"||key=="content-encoding")identity=false;
            }
        }
        start=end+2;
    }
    if(html&&identity&&complete){
        const auto body=lower(raw.substr(split+4));
        const auto form=body.find("<form");
        const auto close=body.find("</form",form);
        if(form==std::string::npos)result.form="No";
        else if(close!=std::string::npos){
            result.form="No";
            auto pos=form;
            while((pos=body.find("<input",pos))<close){
                const auto end=tagEnd(body,pos);
                if(end==std::string::npos||end>close){result.form="Unknown";break;}
                const auto type=attr(body.substr(pos,end-pos+1),"type");
                if(type=="password"){result.form="Yes";break;}
                pos=end+1;
            }
        }
    }
    return result;
}
}
