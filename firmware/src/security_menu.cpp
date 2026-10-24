#include "security_menu.h"
#include "scan_profiles.h"
#include "attack_frames.h"
namespace hackerphone {
using A=SecurityAction;using P=SecurityPage;
#define PAGE(label,page) {label,A::Page,uint8_t(P::page)}
#define SCAN(label,profile) {label,A::Scan,uint8_t(ScanProfile::profile)}
#define ATTACK(label,mode) {label,A::Attack,uint8_t(AttackMode::mode)}
static const SecurityItem root[]={PAGE("WiFi",Wifi),PAGE("Bluetooth",Bluetooth),{"Recon missions",A::Mission},{"Device radar",A::Radar},{"Saved device / SSID lists",A::Lists},{"Stop all tools",A::Stop},{"Capabilities / limits",A::Limits},{"All tools (classic menu)",A::Legacy}};
static const SecurityItem wifi[]={PAGE("Sniffers",WifiSniffers),PAGE("Scanners",WifiScanners),PAGE("Attacks",WifiAttacks),{"Select AP / client",A::Targets},{"SSID list editor",A::Ssids},{"Channel analyzer",A::Channels},{"Connected network tools",A::Network},{"Radio MAC settings",A::Mac},{"Saved lists",A::Lists},{"Stop all tools",A::Stop}};
static const SecurityItem ble[]={PAGE("Scanners",BleScanners),PAGE("Attacks",BleAttacks),{"BLE analyzer",A::Monitor,2},{"Fox hunt",A::Hunt,4},{"GATT explorer",A::Gatt},{"FindMy monitor",A::Scan,9},{"Saved lists",A::Lists},{"Stop all tools",A::Stop}};
static const SecurityItem sniffers[]={SCAN("Probe requests",Probes),SCAN("Beacon sniff",AccessPoints),SCAN("Stations",Stations),SCAN("EAPOL sniff",Eapol),{"Record EAPOL PCAP",A::Eapol},SCAN("Deauth / disassoc sniff",Disconnects),{"Raw WiFi capture",A::Capture},SCAN("SAE commit sniff",Sae),{"Packet monitor",A::Monitor,1},{"CSI motion monitor",A::Csi},{"Traffic alerts",A::Alerts}};
static const SecurityItem wifiScanners[]={SCAN("Scan access points",AccessPoints),SCAN("Scan stations",Stations),SCAN("Pwnagotchi",Pwnagotchi),SCAN("Espressif",Espressif),SCAN("PineScan",Pineapple),SCAN("MultiSSID",MultiSsid),SCAN("Remote ID drones",Drone),SCAN("Ring / cameras",Ring),{"Fox hunt APs",A::Hunt,1},{"Channel analyzer",A::Channels}};
static const SecurityItem bleScanners[]={SCAN("Scan all BLE",Ble),SCAN("Skimmers",Skimmer),SCAN("FindMy / AirTag",FindMy),SCAN("Flipper Zero",Flipper),SCAN("Flock",Flock),SCAN("Meta / Ray-Ban",Glasses),SCAN("iBeacon",IBeacon),SCAN("Remote ID drones",Drone),SCAN("Axon",Axon),SCAN("Trackers",Trackers),{"BLE analyzer",A::Monitor,2}};
static const SecurityItem wifiAttacks[]={ATTACK("Beacon spam (random)",RandomBeacons),ATTACK("Beacon spam (SSID list)",SsidList),ATTACK("Rickroll beacons",Rickroll),ATTACK("Funny beacons",FunnyBeacons),ATTACK("Beacon mimic",CloneBeacon),ATTACK("AP spam",ApSpam),ATTACK("Probe requests",Probe),ATTACK("Authentication",Authentication),ATTACK("Deauth",Deauthentication),ATTACK("Disassociation",Disassociation),ATTACK("Active EAPOL",ActiveEapol),ATTACK("Bad message",BadMessage),ATTACK("Sleep",AssociationSleep),ATTACK("SAE commit",SaeCommit),ATTACK("Channel switch (CSA)",ChannelSwitch),ATTACK("Quiet",Quiet),{"Target / list settings",A::Targets,1},{"Evil portal / hotspot",A::Network},{"Stop transmission",A::Stop}};
static const SecurityItem bleAttacks[]={ATTACK("Sour Apple",SourApple),ATTACK("Apple Juice",AppleJuice),ATTACK("Swiftpair Spam",SwiftPair),ATTACK("Samsung BLE Spam",Samsung),ATTACK("Google BLE Spam",FastPair),ATTACK("Flipper BLE Spam",Flipper),ATTACK("BLE Spam All",BleMix),{"Spoof AirTag (replay)",A::Replay},{"FindMyBeep / sound",A::Sound},{"FindMy live sound",A::LiveSound},{"Stop transmission",A::Stop}};
const SecurityItem* securityItems(P p,unsigned& count){
#define ITEMS(name) count=sizeof(name)/sizeof(name[0]);return name
  switch(p){case P::Root:{ITEMS(root);}case P::Wifi:{ITEMS(wifi);}case P::Bluetooth:{ITEMS(ble);}case P::WifiSniffers:{ITEMS(sniffers);}case P::WifiScanners:{ITEMS(wifiScanners);}case P::BleScanners:{ITEMS(bleScanners);}case P::WifiAttacks:{ITEMS(wifiAttacks);}case P::BleAttacks:{ITEMS(bleAttacks);}default:count=0;return nullptr;}
}
const char* securityTitle(P p){static const char* titles[]={"SECURITY","WIFI","BLUETOOTH","WIFI SNIFFERS","WIFI SCANNERS","BLE SCANNERS","WIFI ATTACKS","BLE ATTACKS"};return unsigned(p)<unsigned(P::Count)?titles[unsigned(p)]:"SECURITY";}
P securityParent(P p){switch(p){case P::WifiSniffers:case P::WifiScanners:case P::WifiAttacks:return P::Wifi;case P::BleScanners:case P::BleAttacks:return P::Bluetooth;default:return P::Root;}}
}
