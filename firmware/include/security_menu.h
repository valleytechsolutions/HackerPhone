#pragma once
#include <stddef.h>
#include <stdint.h>
namespace hackerphone {
enum class SecurityPage:uint8_t {Root,Wifi,Bluetooth,WifiSniffers,WifiScanners,BleScanners,WifiAttacks,BleAttacks,Count};
enum class SecurityAction:uint8_t {Page,Scan,Radar,Channels,Alerts,Capture,Eapol,Attack,Targets,Network,Lists,LiveSound,Sound,Replay,Hunt,Gatt,Mission,Ssids,Mac,Stop,Monitor,Csi,Limits,Legacy};
struct SecurityItem {const char* label;SecurityAction action;uint8_t value=0;};
const SecurityItem* securityItems(SecurityPage page,unsigned& count);
const char* securityTitle(SecurityPage page);
SecurityPage securityParent(SecurityPage page);
}
