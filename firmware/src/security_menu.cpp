#include "security_menu.h"
#include "scan_profiles.h"
#include "attack_frames.h"
namespace hackerphone {
using A=SecurityAction;using P=SecurityPage;
#define PAGE(label,page) {label,A::Page,uint8_t(P::page)}
#define SCAN(label,profile) {label,A::Scan,uint8_t(ScanProfile::profile)}
#define ATTACK(label,mode) {label,A::Attack,uint8_t(AttackMode::mode)}
#define BACK {"Back",A::Back}
// Independent dispatch table referencing the public v1.19.2 names and order.
static const SecurityItem root[]={{"Recon",A::Mission},PAGE("WiFi",Wifi),PAGE("Bluetooth",Bluetooth),PAGE("HackerPhone tools",Extras),{"Stop all tools",A::Stop},{"Capabilities / limits",A::Limits}};
static const SecurityItem wifi[]={BACK,PAGE("Sniffers",WifiSniffers),PAGE("Scanners",WifiScanners),PAGE("Attacks",WifiAttacks),PAGE("General",WifiGeneral)};
static const SecurityItem ble[]={BACK,PAGE("Sniffers",BleScanners),PAGE("Bluetooth Attacks",BleAttacks)};
static const SecurityItem sniffers[]={BACK,SCAN("Probe Request Sniff",Probes),SCAN("Beacon Sniff",AccessPoints),SCAN("Deauth Sniff",Disconnects),SCAN("Remote ID Scan",Drone),SCAN("Remote ID Devices",Drone),{"Packet Count",A::Monitor,1},SCAN("EAPOL/PMKID Scan",Eapol),{"Packet Monitor",A::Monitor,1},{"Channel Analyzer",A::Channels},{"Channel Summary",A::Channels},{"Raw Capture",A::Capture},SCAN("Detect Pwnagotchi",Pwnagotchi),SCAN("Detect Pineapple",Pineapple),SCAN("Detect MultiSSID",MultiSsid),SCAN("Scan AP/STA",ApSta),{"Fox Hunt",A::Hunt,1},{"MAC Monitor",A::Unavailable},SCAN("SAE Commit",Sae),{"CSI Motion Monitor",A::Csi},{"Wardrive",A::Mission}};
static const SecurityItem wifiScanners[]={BACK,{"Ping Scan",A::Network,1},{"ARP Scan",A::Network,2},{"Port Scan All",A::Network,3},{"SSH Scan",A::Network,4},{"Telnet Scan",A::Network,5},{"SMTP Scan",A::Network,6},{"DNS Scan",A::Network,7},{"HTTP Scan",A::Network,8},{"HTTPS Scan",A::Network,9},{"RDP Scan",A::Network,10}};
static const SecurityItem bleScanners[]={BACK,SCAN("Bluetooth Sniffer",Ble),SCAN("Flipper Sniff",Flipper),SCAN("FindMy Sniff",FindMy),SCAN("iBeacon Sniff",IBeacon),SCAN("iBeacon Info",IBeacon),SCAN("FindMy Monitor",FindMy),SCAN("Detect Card Skimmers",Skimmer),{"Bluetooth Analyzer",A::Monitor,2},SCAN("Flock Sniff",Flock),SCAN("Meta Detect",Glasses),{"Fox Hunt",A::Hunt,4}};
static const SecurityItem wifiAttacks[]={BACK,ATTACK("Beacon Spam List",SsidList),ATTACK("Beacon Spam Random",RandomBeacons),ATTACK("Funny SSID Beacon",FunnyBeacons),ATTACK("Rick Roll Beacon",Rickroll),ATTACK("Probe Req Flood",Probe),{"Evil Portal",A::Network,11},ATTACK("Deauth Flood",Deauthentication),ATTACK("AP Clone Spam",ApSpam),ATTACK("Deauth Targeted",Deauthentication),{"Karma",A::Unavailable},ATTACK("Bad Msg",BadMessage),ATTACK("Bad Msg Targeted",BadMessage),ATTACK("Assoc Sleep",AssociationSleep),ATTACK("Assoc Sleep Targ",AssociationSleep),ATTACK("SAE Commit Flood",SaeCommit),ATTACK("Channel Switch",ChannelSwitch),ATTACK("Quiet Time",Quiet)};
static const SecurityItem bleAttacks[]={BACK,ATTACK("Sour Apple",SourApple),ATTACK("Apple Juice",AppleJuice),ATTACK("Swiftpair Spam",SwiftPair),ATTACK("Samsung BLE Spam",Samsung),ATTACK("Google BLE Spam",FastPair),ATTACK("Flipper BLE Spam",Flipper),ATTACK("BLE Spam All",BleMix),{"Spoof Airtag",A::Replay},PAGE("FindMy Sound",FindMyBeep)};
static const SecurityItem general[]={BACK,{"Generate SSIDs",A::Ssids,2},{"Select probe SSIDs",A::Unavailable},{"Add SSIDs",A::Ssids,0},{"Clear SSIDs",A::Ssids,6},{"Clear APs",A::ClearObserved,1},{"Clear Stations",A::ClearObserved,2},{"Select EP HTML File",A::Unavailable},{"Select APs",A::Targets},{"View AP Info",A::Details},{"Select Stations",A::Client},{"Join WiFi",A::Network,12},{"Join Saved WiFi",A::Network,13},{"Manage Saved WiFi",A::Unavailable},{"Start AP",A::Network,14},{"Host AP Info",A::Network,15},{"Set MACs",A::Mac},{"Shutdown WiFi",A::Stop},{"Upload Wardrive Logs",A::Files}};
static const SecurityItem findmy[]={BACK,{"Beep selected",A::Sound},{"Beep all",A::LiveSound},{"Stop",A::Stop}};
static const SecurityItem extras[]={BACK,{"Device radar",A::Radar},SCAN("Axon",Axon),SCAN("Ring / cameras",Ring),SCAN("Trackers",Trackers),SCAN("Espressif",Espressif),{"GATT explorer",A::Gatt},{"Traffic alerts",A::Alerts},{"Record EAPOL PCAP",A::Eapol},{"All tools (classic menu)",A::Legacy}};
const SecurityItem* securityItems(P p,unsigned& count){
#define ITEMS(name) count=sizeof(name)/sizeof(name[0]);return name
switch(p){case P::Root:{ITEMS(root);}case P::Wifi:{ITEMS(wifi);}case P::Bluetooth:{ITEMS(ble);}case P::WifiSniffers:{ITEMS(sniffers);}case P::WifiScanners:{ITEMS(wifiScanners);}case P::BleScanners:{ITEMS(bleScanners);}case P::WifiAttacks:{ITEMS(wifiAttacks);}case P::BleAttacks:{ITEMS(bleAttacks);}case P::WifiGeneral:{ITEMS(general);}case P::FindMyBeep:{ITEMS(findmy);}case P::Extras:{ITEMS(extras);}default:count=0;return nullptr;}
}
const char* securityTitle(P p){static const char* titles[]={"SECURITY","WIFI","BLUETOOTH","WIFI SNIFFERS","WIFI SCANNERS","BLE SNIFFERS","WIFI ATTACKS","BLE ATTACKS","WIFI GENERAL","FINDMYBEEP","PHONE TOOLS"};return unsigned(p)<unsigned(P::Count)?titles[unsigned(p)]:"SECURITY";}
P securityParent(P p){switch(p){case P::WifiSniffers:case P::WifiScanners:case P::WifiAttacks:case P::WifiGeneral:return P::Wifi;case P::BleScanners:case P::BleAttacks:return P::Bluetooth;case P::FindMyBeep:return P::BleAttacks;default:return P::Root;}}
}
