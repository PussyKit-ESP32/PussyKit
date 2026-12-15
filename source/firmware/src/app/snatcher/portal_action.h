#pragma once
#include "portal_model.h"
#include <cstring>

namespace PussySnatcher {
// One reviewed form, one selected AP, one explicit approval, one request.
struct PortalAction {
    enum class Status { Empty, Review, Approved, Running, Complete, Failed, Cancelled };
    Status status=Status::Empty;
    uint8_t bssid[6]{};
    std::string host,path,method,body;
    std::string unavailable="No complete supported form prepared";
    bool reject(const char* why){unavailable=why;return false;}
    std::string reviewMessage()const{
        return status==Status::Review?"Supported form ready for review.":"Action unavailable: "+unavailable;
    }
    bool sent=false;

    void clear(){*this=PortalAction{};}
    bool prepare(const std::string& html,const std::string& base,const std::string& gateway,
                 const uint8_t* address){
        clear();
        Form form;form.parse(html);
        if(!form.supported){
            const auto content=lower(html);
            if(content.find("<script")!=std::string::npos)return reject("Page contains scripts; dynamic forms are unsupported");
            if(content.find("<!--")!=std::string::npos)return reject("Page contains comments; conservative form parser rejected it");
            if(content.find("<select")!=std::string::npos)return reject("Select fields are unsupported");
            if(form.fields.empty())return reject("No supported named form fields");
            unavailable=form.reason;return false;
        }
        if(!address||gateway.empty())return reject("Selected AP or gateway unavailable");
        for(char c:gateway)if((c<'0'||c>'9')&&c!='.')return reject("Gateway address is unsupported");
        if(!resolve(base,form.action,gateway,path))return reject("Form action is outside supported same-gateway HTTP scope");
        const std::string values[4]={"pussykit-test","synthetic-test-only","test@example.invalid","Authorized PussyKit test"};
        // Retain hidden values needed by this reviewed form. Never use captured credentials.
        body=form.body(values);
        if(body.size()>2048){clear();return reject("Encoded form exceeds 2048-byte limit");}
        host=gateway;method=form.method;std::memcpy(bssid,address,6);
        status=Status::Review;return true;
    }
    bool approve(const uint8_t* address){
        if(status!=Status::Review||!address||std::memcmp(bssid,address,6))return false;
        status=Status::Approved;return true;
    }
    bool start(const uint8_t* address,const std::string& gateway){
        if(status!=Status::Approved||!address||std::memcmp(bssid,address,6)||host!=gateway){
            if(status==Status::Approved)status=Status::Failed;
            return false;
        }
        status=Status::Running;return true;
    }
    std::string request()const{
        if(status!=Status::Running)return {};
        const auto target=path+(method=="get"&&!body.empty()?(path.find('?')==std::string::npos?"?":"&")+body:"");
        std::string output=(method=="post"?"POST ":"GET ")+target+" HTTP/1.0\r\nHost: "+host+"\r\nConnection: close\r\n";
        if(method=="post")output+="Content-Type: application/x-www-form-urlencoded\r\nContent-Length: "+std::to_string(body.size())+"\r\n";
        return output+"\r\n"+(method=="post"?body:"");
    }
    void finish(bool receivedResponse){if(status==Status::Running)status=receivedResponse?Status::Complete:Status::Failed;}
    void cancel(){
        if(status==Status::Review||status==Status::Approved||status==Status::Running)status=Status::Cancelled;
    }
};
}
