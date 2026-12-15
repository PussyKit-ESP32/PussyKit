#pragma once
#include <cstddef>
#include <cstdint>

namespace PussyRecon {
enum class SsidState:uint8_t { Missing, Empty, Present };
enum WifiDetailKnown:uint32_t {
 KSSID=1u<<0, KRSN=1u<<1, KWPA=1u<<2, KPMF=1u<<3,
 KWPS=1u<<4, KWpsVersion=1u<<5, KWpsState=1u<<6,
 KWpsSelected=1u<<7, KWpsLocked=1u<<8, KDS=1u<<9,
 KHTCaps=1u<<10, KHTOperation=1u<<11, KCountry=1u<<12,
 KBSSLoad=1u<<13, KRates=1u<<14, KRSNManagement=1u<<15,
 KWpsMethods=1u<<16
};
enum WifiDetailIssue:uint32_t {
 ITruncated=1u<<0, IMalformed=1u<<1, IDuplicate=1u<<2,
 IConflict=1u<<3, IUnknownSuite=1u<<4, IUnknownRate=1u<<5,
 IRSNMalformed=1u<<6, IWPAMalformed=1u<<7, IWPSMalformed=1u<<8,
 IHTMalformed=1u<<9, IUnsupportedVersion=1u<<10
};
enum WifiCipher:uint16_t {
 CipherUseGroup=1u<<0, CipherWEP40=1u<<1, CipherTKIP=1u<<2,
 CipherCCMP128=1u<<3, CipherWEP104=1u<<4, CipherBIPCMAC128=1u<<5,
 CipherGCMP128=1u<<6, CipherGCMP256=1u<<7, CipherCCMP256=1u<<8,
 CipherBIPGMAC128=1u<<9, CipherBIPGMAC256=1u<<10,
 CipherBIPCMAC256=1u<<11, CipherNoGroupTraffic=1u<<12,
 CipherUnknown=1u<<15
};
enum WifiAkm:uint16_t {
 AkmEnterprise=1u<<0, AkmPSK=1u<<1, AkmFTEnterprise=1u<<2,
 AkmFTPSK=1u<<3, AkmEnterpriseSHA256=1u<<4, AkmPSKSHA256=1u<<5,
 AkmSAE=1u<<6, AkmFTSAE=1u<<7, AkmSuiteB=1u<<8,
 AkmSuiteB192=1u<<9, AkmFTSHA384=1u<<10, AkmOWE=1u<<11,
 AkmSAEExtended=1u<<12, AkmFTSAEExtended=1u<<13, AkmUnknown=1u<<15
};
// Exactly copied AP-advertisement evidence; no pointers or heap ownership.
// PMF values are meaningful only with KPMF. WPS false is meaningful only
// with its individual K bit. Missing SSID is different from a zero-length IE.
struct WifiDetails {
 uint32_t known=0,issues=0;
 uint16_t rsnGroup=0,rsnPairwise=0,rsnAkm=0,rsnManagement=0;
 uint16_t wpaGroup=0,wpaPairwise=0,wpaAkm=0;
 uint16_t htCapability=0,rates=0,bssStations=0,bssAdmission=0,wpsMethods=0;
 uint8_t htMcs[10]{};
 SsidState ssid=SsidState::Missing;
 uint8_t dsPrimary=0,htPrimary=0,htSecondary=0,widthMHz=0;
 uint8_t wpsVersion=0,wpsState=0,wpsSelectedRegistrar=0,wpsLocked=0;
 char country[3]{};
 uint8_t bssUtilization=0,unknownSuiteCount=0,unknownRateCount=0;
 uint8_t pmfCapable=0,pmfRequired=0,subtype=0;
};
static_assert(sizeof(WifiDetails)<=64,"WiFi details sidecar exceeds 64 bytes");

// Accepts complete 802.11 management bytes without requiring an FCS.
// Returns true for a syntactically bounded AP beacon/probe response envelope.
// Individual malformed/duplicate IE fields have their known bits cleared;
// errors are retained in issues, and unrelated valid IE evidence survives.
bool parseWifiDetails(const uint8_t* frame,size_t size,WifiDetails& out);
const char* ssidStateName(SsidState state);
const char* secondaryChannelName(uint8_t secondary);
}
