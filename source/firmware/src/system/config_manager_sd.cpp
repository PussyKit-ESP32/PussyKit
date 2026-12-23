#include "config_manager.h"
#include <SD_MMC.h>
#include "usb_msc.h"
#include "recon/sd_ownership.h"
namespace PKConfig {
static DeviceStatus status=DeviceStatus::Missing;
DeviceStatus deviceStatus(){return status;}
static bool read(Document&d){if(SD_MMC.cardType()==CARD_NONE){status=DeviceStatus::NoSD;return false;}if(usb_msc_is_active()){status=DeviceStatus::Busy;return false;}if(!SD_MMC.exists("/config.txt")){status=DeviceStatus::Missing;return false;}File f=SD_MMC.open("/config.txt",FILE_READ);if(!f){status=DeviceStatus::IOError;return false;}if(f.isDirectory()||f.size()>8192){f.close();status=DeviceStatus::Invalid;return false;}std::string raw;raw.resize(f.size());auto n=raw.empty()?0:f.read(reinterpret_cast<uint8_t*>(&raw[0]),raw.size());f.close();if(n!=raw.size()){status=DeviceStatus::IOError;return false;}if(!d.load(raw)){status=DeviceStatus::Invalid;return false;}status=DeviceStatus::Ready;return true;}
bool loadDevice(Document&d){if(SD_MMC.cardType()==CARD_NONE){status=DeviceStatus::NoSD;return false;}int owner;PussyRecon::SDLease lease(&owner);if(!lease){status=DeviceStatus::Busy;return false;}return read(d);}
bool saveDevice(const Document&d){int owner;PussyRecon::SDLease lease(&owner);if(!lease||usb_msc_is_active()||SD_MMC.cardType()==CARD_NONE||SD_MMC.exists("/config.txt.pending")||SD_MMC.exists("/config.txt.previous"))return false;
 File f=SD_MMC.open("/config.txt.pending",FILE_WRITE);if(!f)return false;bool ok=f.write(reinterpret_cast<const uint8_t*>(d.text().data()),d.text().size())==d.text().size();f.flush();ok=ok&&!f.getWriteError()&&f.size()==d.text().size();f.close();if(!ok)return false;
 f=SD_MMC.open("/config.txt.pending",FILE_READ);std::string check;check.resize(f.size());size_t got=f.read(reinterpret_cast<uint8_t*>(&check[0]),check.size());f.close();if(got!=check.size()||check!=d.text())return false;
 bool old=SD_MMC.exists("/config.txt");if(old&&!SD_MMC.rename("/config.txt","/config.txt.previous"))return false;if(!SD_MMC.rename("/config.txt.pending","/config.txt")){if(old)SD_MMC.rename("/config.txt.previous","/config.txt");return false;}if(old)SD_MMC.remove("/config.txt.previous");return true;
}
bool ensureDevice(Document&d){if(SD_MMC.cardType()==CARD_NONE){status=DeviceStatus::NoSD;return false;}if(usb_msc_is_active()){status=DeviceStatus::Busy;return false;}bool exists=SD_MMC.exists("/config.txt");if(exists&&!loadDevice(d))return false;auto original=d.text();if(!d.defaults())return false;bool ok=d.text()==original||saveDevice(d);status=ok?DeviceStatus::Ready:DeviceStatus::IOError;return ok;}
}
