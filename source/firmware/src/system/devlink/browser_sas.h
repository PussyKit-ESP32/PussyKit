#pragma once
#include <string>
#include <cstdint>
#include <cstring>
#include <mbedtls/ecdh.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#include <mbedtls/platform_util.h>
namespace pkbrowser {
inline std::string field(const std::string& s){return std::to_string(s.size())+":"+s;}
// Committed ephemeral P-256 exchange. Six digits authenticate the exchange;
// they are NEVER used as an HMAC key or password-derived encryption key.
class SAS {
 mbedtls_ecp_keypair pair_{};
 std::string base_,clientCommit_,serverCommit_,serverPublic_,serverNonce_,context_;
 unsigned char key_[32]{};char digits_[7]{};bool pending_=false,ready_=false;
 using RNG=int(*)(void*,unsigned char*,size_t);
 static std::string hex(const unsigned char* b,size_t n){static const char* d="0123456789abcdef";std::string s;for(size_t i=0;i<n;++i){s+=d[b[i]>>4];s+=d[b[i]&15];}return s;}
 static bool bytes(const std::string& s,unsigned char* b,size_t n){if(s.size()!=n*2)return false;for(size_t i=0;i<n;++i){unsigned v=0;for(unsigned j=0;j<2;++j){char c=s[i*2+j];unsigned x=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:16;if(x==16)return false;v=v*16+x;}b[i]=v;}return true;}
 static std::string digest(const std::string& s){unsigned char hash[32];if(mbedtls_sha256_ret(reinterpret_cast<const unsigned char*>(s.data()),s.size(),hash,0))return {};return hex(hash,32);}
public:
 SAS(){mbedtls_ecp_keypair_init(&pair_);}~SAS(){clear();mbedtls_ecp_keypair_free(&pair_);}
 SAS(const SAS&)=delete;SAS& operator=(const SAS&)=delete;
 void clear(){mbedtls_ecp_keypair_free(&pair_);mbedtls_ecp_keypair_init(&pair_);mbedtls_platform_zeroize(key_,sizeof key_);mbedtls_platform_zeroize(digits_,sizeof digits_);base_.clear();clientCommit_.clear();serverCommit_.clear();serverPublic_.clear();serverNonce_.clear();context_.clear();pending_=ready_=false;}
 bool begin(const std::string& base,const std::string& clientCommit,RNG random){
  if(pending_||ready_||base.size()>512||clientCommit.size()!=64||!random)return false;
  clear();unsigned char nonce[16]{},pub[65]{};size_t n=0;
  bool okay=mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1,&pair_,random,nullptr)==0&&random(nullptr,nonce,sizeof nonce)==0&&mbedtls_ecp_point_write_binary(&pair_.grp,&pair_.Q,MBEDTLS_ECP_PF_UNCOMPRESSED,&n,pub,sizeof pub)==0&&n==65;
  if(okay){base_=base;clientCommit_=clientCommit;serverNonce_=hex(nonce,16);serverPublic_=hex(pub,65);serverCommit_=digest("PKB2-server"+base_+field(serverPublic_)+field(serverNonce_));pending_=serverCommit_.size()==64;}
  mbedtls_platform_zeroize(nonce,sizeof nonce);if(!pending_)clear();return pending_;
 }
 bool reveal(const std::string& clientPublic,const std::string& clientNonce,RNG random){
  if(!pending_||ready_||digest("PKB2-client"+base_+field(clientPublic)+field(clientNonce))!=clientCommit_){clear();return false;}
  unsigned char pub[65]{},nonce[16]{},shared[32]{},salt[32]{},tag[32]{},prk[32]{};
  mbedtls_ecp_point point;mbedtls_mpi z;mbedtls_ecp_point_init(&point);mbedtls_mpi_init(&z);
  const auto* md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  bool okay=md&&bytes(clientPublic,pub,65)&&pub[0]==4&&bytes(clientNonce,nonce,16)&&mbedtls_ecp_point_read_binary(&pair_.grp,&point,pub,sizeof pub)==0&&mbedtls_ecp_check_pubkey(&pair_.grp,&point)==0&&mbedtls_ecdh_compute_shared(&pair_.grp,&z,&point,&pair_.d,random,nullptr)==0&&mbedtls_mpi_write_binary(&z,shared,sizeof shared)==0;
  if(okay){context_=base_+field(clientCommit_)+field(serverCommit_)+field(clientPublic)+field(clientNonce)+field(serverPublic_)+field(serverNonce_);okay=mbedtls_sha256_ret(reinterpret_cast<const unsigned char*>(context_.data()),context_.size(),salt,0)==0;}
  const char info[]="PKB2-download-once\x01"; // RFC 5869: one SHA-256 expand block.
  if(okay)okay=mbedtls_md_hmac(md,salt,sizeof salt,shared,sizeof shared,prk)==0&&mbedtls_md_hmac(md,prk,sizeof prk,reinterpret_cast<const unsigned char*>(info),sizeof(info)-1,key_)==0;
  if(okay){const std::string label="PKB2-code"+context_;okay=mbedtls_md_hmac(md,key_,sizeof key_,reinterpret_cast<const unsigned char*>(label.data()),label.size(),tag)==0;}
  if(okay){unsigned value=((uint32_t(tag[0])<<24)|(uint32_t(tag[1])<<16)|(uint32_t(tag[2])<<8)|tag[3])%1000000;for(int i=5;i>=0;--i){digits_[i]=char('0'+value%10);value/=10;}digits_[6]=0;ready_=true;pending_=false;}
  mbedtls_ecp_point_free(&point);mbedtls_mpi_free(&z);mbedtls_ecp_keypair_free(&pair_);mbedtls_ecp_keypair_init(&pair_);
  mbedtls_platform_zeroize(shared,sizeof shared);mbedtls_platform_zeroize(salt,sizeof salt);mbedtls_platform_zeroize(tag,sizeof tag);mbedtls_platform_zeroize(prk,sizeof prk);
  if(!okay)clear();return okay;
 }
 const std::string& commitment()const{return serverCommit_;}
 const std::string& publicKey()const{return serverPublic_;}
 const std::string& nonce()const{return serverNonce_;}
 const std::string& context()const{return context_;}
 const unsigned char* key()const{return key_;}
 const char* digits()const{return ready_?digits_:"";}
 void forgetKey(){mbedtls_platform_zeroize(key_,sizeof key_);}
};
}
