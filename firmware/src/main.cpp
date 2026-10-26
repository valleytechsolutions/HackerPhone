#include "mp24_board.h"
#include "mp24_display.h"
#include "radio_service.h"
#include "capture_format.h"
#include "radar_colors.h"
#include "logo_assets.h"
#include <esp_timer.h>
#include <math.h>
#include <Preferences.h>
#include "ui_theme.h"
#include "storage_service.h"
#include "vendor_db.h"
#include "ble_explorer.h"
#include "lab_tools.h"
#include "attack_service.h"
#include "ir_service.h"
#include "network_service.h"
#include "network_format.h"
#include "saved_lists.h"
#include "tracker_service.h"
#include <esp_wifi.h>
#include <esp_sleep.h>
#include "music_service.h"
#include "led_service.h"
#include "device_controls.h"
#include "list_editor.h"
#include "mission_service.h"
#include "file_service.h"
#include "tone_service.h"
#include "upload_service.h"
#include "cellular_service.h"
#include "voice_service.h"
#include "contacts.h"
#include "security_menu.h"
#include "csi_service.h"
#include "message_service.h"
#include "mms_service.h"
#include "wallpaper_service.h"

using namespace hackerphone;
static mp24::ModemTransport transport;
static PhoneCore phone(transport);
enum class Screen {Home,Dial,Messages,Compose,ConfirmSms,Recon,Targets,Hunt,Files,FileView,Settings,Diagnostics,Incoming,Tools,Channels,Alerts,TargetTools,TargetInfo,Gatt,Lab,LabConfirm,Attacks,AttackConfirm,AttackRun,Infrared,IrSignal,Scanners,PacketMonitor,Network,NetEdit,NetReview,NetResults,TrackerConfirm,AttackConfig,SavedLists,TrackerLiveConfirm,TrackerLiveRun,Music,Leds,Playlist,Mission,MacSettings,FileActions,TrashConfirm,Tones,UploadReview,Cellular,CellularPassword,Contacts,ContactView,ContactName,ContactNumber,ContactDelete,Security,SecurityInfo,Csi,Chats,Chat,MessageRead,Wallpapers,Photo,MessageContacts,PhoneMenu,RecentCalls,RecentCallView,Drafts,MessageActions};
static Screen screen=Screen::Home,photoReturn=Screen::Files;
static SecurityPage securityPage=SecurityPage::Root;
static bool securityActive=false;
static int securitySelection=0;
static SecurityAction targetShortcut=SecurityAction::Hunt;
static PowerButton powerButton;
static bool locked=false,shuttingDown=false,cutRequested=false,modemPowerdown=false;
static uint32_t shutdownAt=0,volumeAt=0,volumeSaveAt=0;
static int nextMusic=0;
static bool musicBrowsing=false;static unsigned playlistIndex=0,uploadChoice=0;

static int menu=0,targetIndex=0,fileIndex=0,fileCount=0;
static String recipient,message,dialNumber,currentPath="/",filePreview;
static String fileNames[32],filePaths[32];static bool fileDirs[32];
static String cellularPassword;static bool cellularShare=false;
static unsigned filePage=0;static bool fileMore=false;
static File browseDirectory;static bool fileLoading=false;static unsigned fileSkip=0;
static uint32_t previewOffset=0,previewSize=0;
static bool irBrowsing=false;
static String notice;
static uint32_t noticeAt=0,lastDraw=0,lastSave=0;
static uint8_t previousDigit=255,tapIndex=0;static uint32_t tapAt=0;
static File session;static bool logging=false;
static char sessionPath[80]{};
static bool ready=false;
static bool smsSubmitted=false,smsDraftCleared=true,smsUpper=false,readPhotoSaved=false;
static unsigned smsCursor=0,readMessage=0,readOffset=0,chatRows[MessageIndex::Capacity],chatCount=0;
static unsigned chatUnread[MessageIndex::Capacity]{};
static ChatMessage openedMessage;
static bool openedMessageValid=false;
static String chatPeer;
static uint32_t draftAt=0;
static String savedDraft,savedRecipient,observedDraft,observedRecipient,submittedText,submittedPeer;
static DraftBook drafts,draftCandidate;
static CallBook recentCalls;
static uint32_t draftGeneration=0,callGeneration=0;
static bool draftsReady=false,callsReady=false,callsDirty=false;
static unsigned recentIndex=0;
static uint32_t callsSaveAt=0;
static void notify(const char* text);
static bool persistDraft();
static String unavailableTool;
static String peerName(const char* peer);
static Preferences preferences;
struct NvsPhoneMemory:PhoneMemoryStorage {
 const char* keys[2];NvsPhoneMemory(const char* a,const char* b):keys{a,b}{}
 size_t read(unsigned slot,uint8_t* p,size_t capacity)override{size_t n=preferences.getBytesLength(keys[slot]);if(n>capacity)return capacity+1;return n?preferences.getBytes(keys[slot],p,n):0;}
 bool write(unsigned slot,const uint8_t* p,size_t n)override{return preferences.putBytes(keys[slot],p,n)==n;}
};
static NvsPhoneMemory draftStorage("drafts0","drafts1"),callStorage("calls0","calls1");
static ContactBook contacts,contactDraft;
static uint32_t contactGeneration=0;
static bool contactsReady=false,contactUpper=true;
static unsigned contactIndex=0;
static Screen contactsReturn=Screen::Home;static int contactsReturnMenu=1;
static String contactName,contactNumber;
struct NvsContacts:ContactStorage {
  size_t read(unsigned slot,uint8_t* bytes,size_t capacity)override{const char* key=slot?"contacts1":"contacts0";size_t n=preferences.getBytesLength(key);if(n>capacity)return capacity+1;return n?preferences.getBytes(key,bytes,n):0;}
  bool write(unsigned slot,const uint8_t* bytes,size_t n)override{return preferences.putBytes(slot?"contacts1":"contacts0",bytes,n)==n;}
};
static NvsContacts contactStorage;
static unsigned themeIndex=0;
static String peerName(const char* peer){int found=contacts.find(peer);return found>=0?String(contacts.at(found)->name):String(peer);}
static void chatList(bool threads){
  static uint32_t revision=~0u;static bool wasThreads=false;static String peer;
  if(revision==messagesRevision()&&wasThreads==threads&&(threads||peer==chatPeer))return;
  revision=messagesRevision();wasThreads=threads;peer=chatPeer;chatCount=0;
  for(int i=int(messagesCount())-1;i>=0;--i){auto* m=messageAt(i);if(!m)continue;
    if(!threads){if(sameMessagePeer(m->peer,chatPeer.c_str()))chatRows[chatCount++]=i;}
    else{int found=-1;for(unsigned j=0;j<chatCount;++j)if(sameMessagePeer(m->peer,messageAt(chatRows[j])->peer)){found=j;break;}
      if(found<0){found=chatCount;chatRows[chatCount]=i;chatUnread[chatCount++]=0;}if(m->unread)++chatUnread[found];}
  }
}
static void openChats(const char* focus=nullptr){screen=Screen::Chats;menu=0;chatList(true);if(focus)for(unsigned i=0;i<chatCount;++i)if(sameMessagePeer(messageAt(chatRows[i])->peer,focus))menu=i+1;}
static void openChat(const char* peer,uint32_t focus=0){chatPeer=peer;screen=Screen::Chat;menu=0;chatList(false);if(focus)for(unsigned i=0;i<chatCount;++i)if(messageAt(chatRows[i])->id==focus)menu=i+1;}
static bool persistDraft(){
  // A number being entered is a selection, not an empty replacement draft.
  if(screen==Screen::Messages&&message.isEmpty())return true;
  if(message==savedDraft&&recipient==savedRecipient)return true;
  if(!draftsReady){notify("Draft storage needs recovery");return false;}
  draftCandidate=drafts;if(!draftCandidate.set(recipient.c_str(),message.c_str())){notify("8 drafts saved; finish one first");return false;}
  if(!saveDrafts(draftStorage,draftCandidate,draftGeneration)){notify("Draft save failed; keep editing");return false;}
  drafts=draftCandidate;savedDraft=message;savedRecipient=recipient;return true;
}
static void composeFor(const char* peer){
  String next=peer;if(!persistDraft())return;
  int found=drafts.find(next.c_str());if(found<0&&drafts.count()==DraftBook::Capacity){notify("8 drafts saved; finish one first");return;}
  recipient=next;message=found>=0?drafts.at(found)->text:"";
  savedDraft=message;savedRecipient=recipient;smsCursor=message.length();previousDigit=255;screen=Screen::Compose;
}
static bool newRecipient(){if(!persistDraft())return false;recipient="";message="";savedDraft=message;savedRecipient=recipient;screen=Screen::Messages;return true;}
static const char* callKind(CallKind kind){return kind==CallKind::Dialled?"Dialled":kind==CallKind::Received?"Received":kind==CallKind::Declined?"Declined":"Missed";}
static const char* smsState(Outcome o){return o==Outcome::Accepted?"Sent to carrier":o==Outcome::Pending?"Sending...":o==Outcome::Uncertain?"Unknown - no auto retry":o==Outcome::Failed||o==Outcome::TimedOut?"Not sent":"Received";}

static const Theme& theme(){return themes[themeIndex];}
static unsigned targetFilter=0,detailPage=0,gattIndex=0,eventIndex=0;
static bool handshakePage=false;
static LabMode pendingLab=LabMode::Off;
static AttackMode pendingAttack=AttackMode::Beacon;
static char vendorName[48]{};
static String networkSsid="HackerPhone-Lab",networkPassword,networkHost="192.168.4.1",networkEdit;
static unsigned networkField=0,networkSelection=0,networkResult=0;
static bool networkUpper=false,networkShowPassword=false;
static String ipText(uint32_t address){char s[16];formatIpv4(address,s);return s;}
static const char* modeName(){return radioMode==RadioMode::Combined?"WiFi + BLE":radioMode==RadioMode::Wifi?"WiFi only":"BLE only";}
static void setTheme(unsigned index){themeIndex=index%ThemeCount;preferences.putUChar("theme",themeIndex);}
static bool targetVisible(const Target& t){return scanMatches(t,ScanProfile(targetFilter));}
static void cacheVendor(){vendorName[0]=0;auto& t=recon.targets[targetIndex];if(t.used)lookupVendor(t.mac,t.ble,t.addressType,vendorName);}
static void nextTarget(int step){for(unsigned i=0;i<ReconCore::Capacity;++i){targetIndex=(targetIndex+ReconCore::Capacity+step)%ReconCore::Capacity;if(targetVisible(recon.targets[targetIndex]))break;}recon.pinned=targetVisible(recon.targets[targetIndex])?targetIndex:-1;cacheVendor();}
static bool startListening(){if(phone.state().phonePriority())return false;irStop();trackerLiveStop();attackStop();labStop();networkStop();if(networkStatus().busy)return false;auto g=gattStatus();if(g.busy||g.connected){gattStop();return false;}return radioStart();}
static void stopTools(){if(logging){session.flush();session.close();logging=false;}missionStop();irStop();trackerLiveStop();attackStop();labStop();networkStop();gattStop();radioStop();captureStop();recon.selected=recon.pinned=-1;}
static void openInfrared(){stopTools();if(logging){session.flush();session.close();logging=false;}screen=Screen::Infrared;menu=0;}

static const char* simName(){const auto& p=phone.state();if(!p.online){auto data=cellularStatus();return data.starting?"CONNECTING LTE":data.connected?"LTE data connected":"MODEM OFFLINE";}switch(p.sim){case Sim::Absent:return "NO SIM";case Sim::Ready:return p.registered()?"LTE connected":p.registration==3?"NETWORK DENIED":p.registration==2?"SEARCHING":"NOT REGISTERED";case Sim::PinRequired:return "SIM PIN";case Sim::PukRequired:return "SIM PUK";case Sim::Fault:return "SIM ERROR";default:return "CHECKING SIM";}}
static void notify(const char* text){notice=text;noticeAt=millis();}
static void openContacts(){
  if(screen!=Screen::Contacts&&screen!=Screen::ContactView&&screen!=Screen::ContactName&&screen!=Screen::ContactNumber&&screen!=Screen::ContactDelete){contactsReturn=screen;contactsReturnMenu=menu;}
  screen=Screen::Contacts;menu=0;
}
static void editContact(bool existing,const String& number=""){
  if(!contactsReady){notify("Contact storage needs recovery");return;}
  const Contact* c=existing?contacts.at(contactIndex):nullptr;
  if(!existing)contactIndex=contacts.count();
  if(contactIndex>=ContactBook::Capacity){notify("Contact book full (64)");return;}
  contactName=c?c->name:"";contactNumber=c?c->number:number;contactUpper=true;previousDigit=255;screen=Screen::ContactName;
}
static bool commitContact(bool remove=false){
  if(!contactsReady)return false;contactDraft=contacts;
  if(remove?!contactDraft.erase(contactIndex):!contactDraft.set(contactIndex,contactName.c_str(),contactNumber.c_str())){notify("Check name and number");return false;}
  if(!saveContacts(contactStorage,contactDraft,contactGeneration)){notify("Save failed; try again");return false;}
  contacts=contactDraft;notify(remove?"Contact deleted":"Contact saved");return true;
}
static bool startCellHotspot(){auto c=cellularStatus();if(!c.connected||cellularPassword.length()<8||phone.state().phonePriority())return false;stopTools();if(!networkHotspot("HackerPhone-4G",cellularPassword.c_str(),false))return false;cellularShare=true;return true;}
static uint16_t color(uint32_t c){return mp24::lcd.color565(c>>16,c>>8,c);}
static void text(int x,int y,const String& s,uint16_t fg=TFT_WHITE){mp24::frame.setTextColor(fg);mp24::frame.drawString(s,x,y,1);}
static void wrap(int x,int y,const String& s,int width=24,int maxLines=7){for(int line=0;line<maxLines&&size_t(line*width)<s.length();++line)text(x,y+line*10,s.substring(line*width,(line+1)*width));}
static void batteryIndicator(){
  auto b=mp24::batteryStatus(millis());auto& f=mp24::frame;
  bool cell=b.power==BatteryPower::Battery;uint16_t fg=b.low?TFT_RED:theme().accent;
  char label[6];if(cell)snprintf(label,sizeof(label),"~%u%%",b.percent);else snprintf(label,sizeof(label),"%s",b.power==BatteryPower::Charging?"CHG":b.power==BatteryPower::Usb?"USB":"--");
  text(112,4,label,cell||b.power!=BatteryPower::Unknown?fg:theme().muted);
  f.drawRect(144,3,12,9,fg);f.fillRect(156,6,2,3,fg);
  if(cell){unsigned width=(unsigned(b.percent)*8+99)/100;if(width)f.fillRect(146,5,width,5,fg);}
  else if(b.power==BatteryPower::Usb||b.power==BatteryPower::Charging){f.drawLine(150,4,147,8,fg);f.drawLine(147,8,152,6,fg);f.drawLine(152,6,149,10,fg);}
}
static void signalIndicator(uint32_t now){
  int bars=phone.state().signalBars(now);auto& f=mp24::frame;
  for(int i=0;i<4;++i){int h=3+i*2;f.fillRect(91+i*4,12-h,3,h,bars>i?theme().accent:theme().muted);if(bars<=i)f.fillRect(92+i*4,13-h,1,h-2,theme().bar);}
  if(bars<0)text(103,4,"?",theme().muted);
  else if(!phone.state().online||!phone.state().registered()){f.drawLine(91,3,106,12,TFT_ORANGE);}
}
static void homeLogo(bool overRain=false){
  const uint16_t* pixels=vtsPixels;int width=vtsWidth,height=vtsHeight;
  switch(theme().logo){
    case ThemeLogo::Bwm:pixels=bwmPixels;width=bwmWidth;height=bwmHeight;break;
    case ThemeLogo::Biscuit:pixels=biscuitPixels;width=biscuitWidth;height=biscuitHeight;break;
    case ThemeLogo::Marauder:pixels=marauderPixels;width=marauderWidth;height=marauderHeight;break;
    default:break;
  }
  if(overRain){
    unsigned h=56,w=unsigned(width)*h/height;int x0=79+(80-w)/2,y0=30+(86-h)/2;
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
      uint16_t c=pgm_read_word(pixels+(y*height/h)*width+x*width/w);
      if(c&0xf79e)mp24::frame.drawPixel(x0+x,y0+y,c);
    }
  }else{mp24::frame.setSwapBytes(true);mp24::frame.pushImage(79+(80-width)/2,30+(86-height)/2,width,height,pixels);}
}
static void header(const char* title){auto& f=mp24::frame;auto net=networkStatus();bool tx=attackStatus.active||lab.mode!=LabMode::Off||trackerLive.active;
  const char* state=tx?"TX ACTIVE":net.portal?"PORTAL":net.hotspot?"WiFi AP":net.connecting?"JOINING":net.connected?(net.busy?"NET SCAN":"WiFi STA"):storageStatus.recording?"REC PCAP":radioRunning?(radioBle?(bleActiveScan?"BLE ASK":"BLE RX"):"WiFi RX"):"";
  f.fillSprite(theme().background);f.fillRect(0,0,160,15,theme().bar);text(5,4,String(title).substring(0,13));signalIndicator(millis());batteryIndicator();text(5,18,simName(),theme().muted);text(102,18,state,tx||storageStatus.recording||net.hotspot?TFT_ORANGE:theme().accent);f.drawFastHLine(0,29,160,0x39e7);}
static void footer(const String& help){mp24::frame.fillRect(0,116,160,12,TFT_BLACK);text(3,118,help,theme().muted);}
static void showResult(Request result){
  const char* names[]={"Request queued","Modem busy","Insert a SIM first","No cellular network","Invalid input","Message exceeds SMS limit","Text not supported yet","Modem write failed"};
  if(result==Request::Busy&&phone.state().call!=Call::Idle)notify("Call in progress; B:End");else notify(names[unsigned(result)]);
}
static void files(){
  browseDirectory.close();fileCount=fileIndex=0;fileMore=fileLoading=false;fileSkip=filePage*32;
  browseDirectory=SD.open(currentPath);if(!browseDirectory||!browseDirectory.isDirectory()){browseDirectory.close();notify("Cannot open directory");return;}fileLoading=true;
}
static void browseTick(){
  if(!fileLoading)return;if(screen!=Screen::Files){browseDirectory.close();fileLoading=false;return;}
  uint32_t started=millis();for(unsigned budget=0;budget<4&&uint32_t(millis()-started)<4;++budget){File entry=browseDirectory.openNextFile();if(!entry){browseDirectory.close();fileLoading=false;break;}
    if(fileSkip){--fileSkip;entry.close();continue;}
    if(fileCount==32){fileMore=true;entry.close();browseDirectory.close();fileLoading=false;break;}
    fileNames[fileCount]=entry.name();int slash=fileNames[fileCount].lastIndexOf('/');if(slash>=0)fileNames[fileCount]=fileNames[fileCount].substring(slash+1);
    filePaths[fileCount]=currentPath+(currentPath.endsWith("/")?"":"/")+fileNames[fileCount];fileDirs[fileCount]=entry.isDirectory();++fileCount;entry.close();
  }
}
static void previewFile(){
  File file=SD.open(filePaths[fileIndex]);filePreview="";previewSize=file?file.size():0;
  if(file&&!file.isDirectory()&&file.seek(previewOffset)){char buffer[168];size_t n=file.readBytes(buffer,sizeof(buffer));for(size_t i=0;i<n;++i)filePreview+=buffer[i]>=32&&buffer[i]<127?buffer[i]:' ';}else notify("Cannot read file");file.close();screen=Screen::FileView;
}
static bool startLog(){
  if(!mp24::cardReady)return false;
  if(!SD.exists("/hackerphone"))SD.mkdir("/hackerphone");
  for(unsigned n=1;n<100000;++n){snprintf(sessionPath,sizeof(sessionPath),"/hackerphone/recon-%05u.csv",n);if(!SD.exists(sessionPath))break;if(n==99999)return false;}
  session=SD.open(sessionPath,FILE_WRITE);if(!session)return false;
  session.println("uptime_ms,radio,address,address_type,channel,rssi_dbm,family,confidence,name,evidence");session.flush();logging=true;return true;
}
static void saveTargets(uint32_t now){
  if(!logging||uint32_t(now-lastSave)<5000||phone.state().phonePriority())return;lastSave=now;
  // Do not scan the FAT free-space map in the foreground. Short writes below
  // stop recording without making keypad and modem servicing wait on that scan.
  for(auto& t:recon.targets)if(t.fresh(now)){
    char name[160],evidence[256],line[640];csvField(name,sizeof(name),t.name);csvField(evidence,sizeof(evidence),t.match.evidence);
    snprintf(line,sizeof(line),"%lu,%s,%02X:%02X:%02X:%02X:%02X:%02X,%u,%u,%d,\"%s\",%u,%s,%s\n",static_cast<unsigned long>(now),t.ble?"BLE":"WiFi",t.mac[0],t.mac[1],t.mac[2],t.mac[3],t.mac[4],t.mac[5],t.addressType,t.channel,t.signal.value(),dragon::familyName(t.match.family),unsigned(t.match.confidence),name,evidence);
    if(session.print(line)!=strlen(line)){logging=false;session.close();notify("SD write failed");break;}
  }
  if(logging)session.flush();
}
static void startRecon(){if(startListening()){screen=Screen::Recon;recon.pinned=-1;targetFilter=0;if(!logging)startLog();}else notify("Radio initialization failed");}
static void listTargets(){if(!targetVisible(recon.targets[targetIndex]))nextTarget(1);else cacheVendor();}
static void browse(unsigned filter){targetFilter=filter;recon.selected=-1;listTargets();recon.pinned=targetVisible(recon.targets[targetIndex])?targetIndex:-1;screen=Screen::Targets;}
static void chooseScanner(unsigned i){targetShortcut=SecurityAction::Hunt;if(i>=unsigned(ScanProfile::Count))return;stopTools();radioMode=RadioMode(scanDefinitions[i].radio);if(startListening())browse(i);else notify("Radio unavailable");}
static uint16_t wifiRates[48]{},bleRates[48]{};
static uint32_t ratesAt=0,previousWifi=0,previousBle=0;static unsigned rateHead=0;
static void sampleRates(uint32_t now){uint32_t elapsed=now-ratesAt;if(elapsed<1000)return;ratesAt=now;
  wifiRates[rateHead]=std::min<uint32_t>(65535,uint64_t(recon.wifiFrames-previousWifi)*1000/elapsed);
  bleRates[rateHead]=std::min<uint32_t>(65535,uint64_t(recon.bleFrames-previousBle)*1000/elapsed);
  previousWifi=recon.wifiFrames;previousBle=recon.bleFrames;rateHead=(rateHead+1)%48;}
static void menuRows(const String* items,unsigned count){int first=menu/6*6;for(unsigned row=0;row<6&&first+row<int(count);++row){int i=first+row;if(i==menu)mp24::frame.fillRoundRect(2,33+row*13,156,12,2,theme().selection);text(5,35+row*13,items[i].substring(0,25));}}
static void moveMenu(mp24::Key k,unsigned count){if(!count){menu=0;return;}if(menu<0||unsigned(menu)>=count)menu=0;if(k==mp24::Down)menu=(menu+1)%count;if(k==mp24::Up)menu=(menu+count-1)%count;}
static const char* confidence(dragon::Confidence c){switch(c){case dragon::Confidence::Strong:return "Strong";case dragon::Confidence::Medium:return "Medium";case dragon::Confidence::Low:return "Low";default:return "No signature";}}
static String macText(const uint8_t* mac){char b[18];snprintf(b,sizeof(b),"%02X:%02X:%02X:%02X:%02X:%02X",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);return b;}
static bool saveGatt(){
  if(!mp24::cardReady)return false;if(!SD.exists("/hackerphone"))SD.mkdir("/hackerphone");
  char path[64];snprintf(path,sizeof(path),"/hackerphone/gatt-%08lx.csv",(unsigned long)millis());if(SD.exists(path))return false;
  File out=SD.open(path,FILE_WRITE);if(!out)return false;bool ok=out.println("handle,service_uuid,characteristic_uuid,properties")>0;
  GattRow row;for(unsigned i=0;gattRow(i,row);++i){char line[128];int n=snprintf(line,sizeof(line),"%u,%s,%s,%u\n",row.handle,row.service,row.uuid,row.flags);if(out.write((const uint8_t*)line,n)!=size_t(n)){ok=false;break;}}out.flush();out.close();return ok;
}
static void digitInput(uint8_t digit,uint32_t now){
  if(screen==Screen::ContactNumber){if(contactNumber.length()<21)contactNumber+=char('0'+digit);return;}
  if(screen==Screen::ContactName){
    static const char* keys[]={" 0",".,'-1","abc2","def3","ghi4","jkl5","mno6","pqrs7","tuv8","wxyz9"};
    bool repeat=previousDigit==digit&&uint32_t(now-tapAt)<800&&contactName.length();
    if(repeat){tapIndex=(tapIndex+1)%strlen(keys[digit]);contactName.remove(contactName.length()-1);}else{if(contactName.length()>=24)return;tapIndex=0;}
    char c=keys[digit][tapIndex];contactName+=contactUpper?char(toupper(c)):c;previousDigit=digit;tapAt=now;return;
  }
  if(screen==Screen::NetEdit){
    if(networkField==2){if(networkEdit.length()<15)networkEdit+=char('0'+digit);return;}
    static const char* keys[]={" 0",".,?!1","abc2","def3","ghi4","jkl5","mno6","pqrs7","tuv8","wxyz9"};
    bool repeat=previousDigit==digit&&uint32_t(now-tapAt)<800&&networkEdit.length();
    if(repeat){tapIndex=(tapIndex+1)%strlen(keys[digit]);networkEdit.remove(networkEdit.length()-1);}else{if(networkEdit.length()>=(networkField==0?32:63))return;tapIndex=0;}
    char ch=keys[digit][tapIndex];networkEdit+=networkUpper?char(toupper(ch)):ch;previousDigit=digit;tapAt=now;return;
  }
  if(screen==Screen::Home){screen=Screen::Dial;dialNumber="";}
  if(screen==Screen::Dial){if(phone.state().call!=Call::Idle)return;if(dialNumber.length()<21)dialNumber+=char('0'+digit);return;}
  if(screen==Screen::Messages){if(recipient.length()<21)recipient+=char('0'+digit);return;}
  if(screen!=Screen::Compose)return;
  static const char* keys[]={" 0",".,?!1","abc2","def3","ghi4","jkl5","mno6","pqrs7","tuv8","wxyz9"};
  bool repeat=previousDigit==digit&&uint32_t(now-tapAt)<800&&smsCursor>0;
  if(repeat){tapIndex=(tapIndex+1)%strlen(keys[digit]);message.remove(--smsCursor,1);}
  else{if(message.length()>=160){notify("Message exceeds SMS limit");return;}tapIndex=0;}
  char letter=keys[digit][tapIndex];if(smsUpper)letter=toupper(letter);
  message=message.substring(0,smsCursor)+letter+message.substring(smsCursor);++smsCursor;previousDigit=digit;tapAt=now;
}
static void key(mp24::Key k,uint32_t now){
  if(k==mp24::None)return;
  wallpaperNudge(now);
  if(shuttingDown)return;
  if(k==mp24::VolumeUp||k==mp24::VolumeDown){musicVolume(int(musicStatus().volume)+(k==mp24::VolumeUp?5:-5));volumeAt=volumeSaveAt=now;return;}
  if(locked)return;

  if(attackStatus.active&&screen!=Screen::AttackRun)attackStop();
  if(unsigned(k)<=unsigned(mp24::K9)){digitInput(unsigned(k),now);return;}
  if(k==mp24::C){if(smsSubmitted&&phone.state().smsOutcome==Outcome::Pending){notify("Sending: please wait");return;}if(!persistDraft())return;securityActive=false;stopTools();missionStop();irStop();trackerLiveStop();attackStop();labStop();networkStop();gattStop();screen=Screen::Home;menu=0;recon.selected=recon.pinned=-1;return;}
  bool accept=k==mp24::A||k==mp24::Enter;
  if(screen==Screen::Home){if(k==mp24::Down||k==mp24::Right)menu=(menu+1)%9;if(k==mp24::Up||k==mp24::Left)menu=(menu+8)%9;if(accept){switch(menu){case 0:screen=phone.state().phonePriority()?Screen::Incoming:Screen::PhoneMenu;menu=0;break;case 1:openContacts();break;case 2:openChats();break;case 3:securityActive=true;securityPage=SecurityPage::Root;screen=Screen::Security;menu=0;break;case 4:openInfrared();break;case 5:screen=Screen::Files;irBrowsing=false;if(mp24::cardReady)files();break;case 6:screen=Screen::Settings;menu=0;break;case 7:screen=Screen::Diagnostics;break;case 8:screen=Screen::Music;break;}}return;}
  if(screen==Screen::Contacts){moveMenu(k,contacts.count()+1);if(accept){if(menu==0)editContact(false);else{contactIndex=unsigned(menu-1);screen=Screen::ContactView;menu=0;}}if(k==mp24::B){screen=contactsReturn;menu=contactsReturnMenu;}return;}
  if(screen==Screen::ContactView){moveMenu(k,4);const auto* c=contacts.at(contactIndex);if(!c){openContacts();return;}if(accept){if(menu==0){dialNumber=c->number;screen=Screen::Dial;showResult(phone.dial(dialNumber.c_str(),now));}else if(menu==1){openChat(c->number);}else if(menu==2)editContact(true);else screen=Screen::ContactDelete;}if(k==mp24::B){screen=Screen::Contacts;menu=int(contactIndex+1);}return;}
  if(screen==Screen::ContactName){if(accept){String trimmed=contactName;trimmed.trim();if(trimmed.length()){contactName=trimmed;screen=Screen::ContactNumber;}else notify("Enter a contact name");previousDigit=255;}if(k==mp24::B){if(contactName.length())contactName.remove(contactName.length()-1);previousDigit=255;}if(k==mp24::Star){contactUpper=!contactUpper;previousDigit=255;}if(k==mp24::Right||k==mp24::Hash)previousDigit=255;if(k==mp24::D)openContacts();return;}
  if(screen==Screen::ContactNumber){if(k==mp24::Star&&contactNumber.isEmpty())contactNumber="+";if(k==mp24::B){if(contactNumber.length())contactNumber.remove(contactNumber.length()-1);else screen=Screen::ContactName;}if(accept&&commitContact()){screen=Screen::ContactView;menu=0;}if(k==mp24::D)screen=Screen::ContactName;return;}
  if(screen==Screen::ContactDelete){if(accept&&commitContact(true))openContacts();if(k==mp24::B){screen=Screen::ContactView;menu=3;}return;}
  if(screen==Screen::Security){
    unsigned count=0;const auto* items=securityItems(securityPage,count);moveMenu(k,count);
    if(k==mp24::B){if(securityPage==SecurityPage::Root){securityActive=false;screen=Screen::Home;menu=3;}else{securityPage=securityParent(securityPage);menu=0;}return;}
    if(accept){securitySelection=menu;const auto item=items[menu];
      if(item.action!=SecurityAction::Page&&item.action!=SecurityAction::Limits&&item.action!=SecurityAction::Stop&&phone.state().phonePriority()){notify("Call has priority");return;}
      switch(item.action){
        case SecurityAction::Back:if(securityPage==SecurityPage::Root){screen=Screen::Home;securityActive=false;menu=3;}else{securityPage=securityParent(securityPage);menu=0;}break;
        case SecurityAction::Unavailable:unavailableTool=item.label;screen=Screen::SecurityInfo;break;
        case SecurityAction::Page:securityPage=SecurityPage(item.value);menu=0;break;
        case SecurityAction::Scan:chooseScanner(item.value);break;
        case SecurityAction::Radar:startRecon();break;
        case SecurityAction::Channels:radioSetMode(RadioMode::Wifi);if(startListening())screen=Screen::Channels;break;
        case SecurityAction::Alerts:screen=Screen::Alerts;eventIndex=0;break;
        case SecurityAction::Capture:case SecurityAction::Eapol:
          if(storageStatus.recording){captureStop();notify("Capture saved");}else{radioSetMode(RadioMode::Wifi);notify(startListening()&&captureStart(item.action==SecurityAction::Eapol)?"Capture recording":"Capture needs working SD");}break;
        case SecurityAction::Attack:pendingAttack=AttackMode(item.value);screen=Screen::AttackConfirm;break;
        case SecurityAction::Targets:if(item.value==1){screen=Screen::AttackConfig;menu=0;}else{chooseScanner(item.value==2?2:1);targetShortcut=SecurityAction::Targets;notify("A:Select AP D:More tools");}break;
        case SecurityAction::Network:{
          static const NetworkProbe probes[]={NetworkProbe::PingSweep,NetworkProbe::Arp,NetworkProbe::AllPorts,NetworkProbe::Ssh,NetworkProbe::Telnet,NetworkProbe::Smtp,NetworkProbe::Dns,NetworkProbe::Http,NetworkProbe::Https,NetworkProbe::Rdp};
          // Keep an existing WiFi association: the review screen chooses target/run.
          irStop();trackerLiveStop();attackStop();labStop();radioStop();
          screen=Screen::Network;menu=item.value==11?8:item.value==12?3:item.value==13?5:item.value==14?7:item.value==15?9:item.value?11+unsigned(probes[item.value-1]):0;break;}
        case SecurityAction::Lists:screen=Screen::SavedLists;menu=0;break;
        case SecurityAction::LiveSound:screen=Screen::TrackerLiveConfirm;break;
        case SecurityAction::Sound:case SecurityAction::Replay:case SecurityAction::Gatt:case SecurityAction::Hunt:
          chooseScanner(item.action==SecurityAction::Sound||item.action==SecurityAction::Replay?9:item.action==SecurityAction::Gatt?4:item.value);targetShortcut=item.action;break;
        case SecurityAction::Mission:screen=Screen::Mission;menu=0;break;
        case SecurityAction::Ssids:screen=Screen::Playlist;menu=item.value;break;
        case SecurityAction::Files:screen=Screen::Files;irBrowsing=false;currentPath="/hackerphone";filePage=0;files();break;
        case SecurityAction::Details:case SecurityAction::Client:chooseScanner(item.action==SecurityAction::Client?2:1);targetShortcut=item.action;break;
        case SecurityAction::ClearObserved:stopTools();for(auto& t:recon.targets)if(t.used&&!t.ble&&(item.value==1?t.accessPoint:t.station))t={};notify("Observed entries cleared");break;
        case SecurityAction::Mac:screen=Screen::MacSettings;menu=0;break;
        case SecurityAction::Stop:stopTools();notify("All tools stopped");break;
        case SecurityAction::Monitor:radioSetMode(RadioMode(item.value));if(startListening()){screen=Screen::PacketMonitor;handshakePage=false;}break;
        case SecurityAction::Csi:stopTools();if(csiStart(channelLock?channelLock:1))screen=Screen::Csi;else notify("CSI unavailable");break;
        case SecurityAction::Limits:unavailableTool="";screen=Screen::SecurityInfo;break;
        case SecurityAction::Legacy:securityActive=false;screen=Screen::Tools;menu=0;break;
      }
    }return;
  }
  if(screen==Screen::SecurityInfo){if(k==mp24::B){screen=Screen::Security;menu=securitySelection;}return;}
  if(screen==Screen::Csi){if(k==mp24::B){stopTools();screen=Screen::Security;menu=securitySelection;}else if(k==mp24::Left||k==mp24::Right){uint8_t ch=radioChannel;ch=k==mp24::Right?ch%11+1:(ch+9)%11+1;stopTools();if(!csiStart(ch))notify("CSI unavailable");}else if(accept)csiMotion.reset();return;}
  if(screen==Screen::PhoneMenu){
    moveMenu(k,3);if(k==mp24::B){screen=Screen::Home;menu=0;}
    if(accept){if(menu==0){dialNumber="";screen=Screen::Dial;}else if(menu==1)openContacts();else{screen=Screen::RecentCalls;menu=0;}}return;
  }
  if(screen==Screen::RecentCalls){
    moveMenu(k,recentCalls.count());if(k==mp24::B){screen=Screen::PhoneMenu;menu=2;}
    if(accept&&recentCalls.count()){recentIndex=recentCalls.count()-1-menu;screen=Screen::RecentCallView;menu=0;}return;
  }
  if(screen==Screen::RecentCallView){
    auto* call=recentCalls.at(recentIndex);if(!call){screen=Screen::RecentCalls;menu=0;return;}moveMenu(k,3);
    if(k==mp24::B){screen=Screen::RecentCalls;menu=recentCalls.count()-1-recentIndex;}
    if(accept){if(!validNumber(call->peer)){notify("Caller number unavailable");return;}
      if(menu==0){dialNumber=call->peer;screen=Screen::Dial;showResult(phone.dial(dialNumber.c_str(),now));}
      else if(menu==1)openChat(call->peer);else editContact(false,call->peer);}return;
  }
  if(screen==Screen::Incoming){
    if(accept&&phone.state().call==Call::Ringing)showResult(phone.answer(now));
    if(k==mp24::B){if(phone.state().call==Call::Idle){screen=Screen::PhoneMenu;menu=2;}else showResult(phone.hangup(now));}return;
  }
  if(screen==Screen::Dial){
    if(phone.state().call!=Call::Idle){if(k==mp24::B)showResult(phone.hangup(now));return;}
    if(k==mp24::D){screen=Screen::PhoneMenu;menu=0;return;}if(k==mp24::Hash){editContact(false,dialNumber);return;}
    if(k==mp24::Star&&dialNumber.isEmpty())dialNumber="+";
    if(k==mp24::B){if(dialNumber.length())dialNumber.remove(dialNumber.length()-1);else{screen=Screen::PhoneMenu;menu=0;}}
    if(accept){if(dialNumber.isEmpty())openContacts();else showResult(phone.dial(dialNumber.c_str(),now));}return;
  }
  if(screen==Screen::Chats){
    chatList(true);moveMenu(k,chatCount+3);
    if(k==mp24::B){screen=Screen::Home;menu=2;return;}
    if(accept){
      if(menu==0){if(!persistDraft())return;screen=Screen::MessageContacts;menu=0;}
      else if(menu<=int(chatCount))openChat(messageAt(chatRows[menu-1])->peer);
      else if(menu==int(chatCount)+1){if(!persistDraft())return;screen=Screen::Drafts;menu=0;}
      else showResult(phone.readInbox(now));
    }return;
  }
  if(screen==Screen::MessageContacts){
    moveMenu(k,contacts.count()+1);
    if(k==mp24::B){openChats();return;}
    if(accept){if(menu==0)newRecipient();else composeFor(contacts.at(menu-1)->number);}return;
  }
  if(screen==Screen::Drafts){
    moveMenu(k,drafts.count());if(k==mp24::B)openChats();
    if(accept&&drafts.count()){String peer=drafts.at(menu)->peer;if(peer.isEmpty()){composeFor("");screen=Screen::Messages;}else composeFor(peer.c_str());}return;
  }
  if(screen==Screen::MessageActions){
    if(!openedMessageValid){openChats();return;}moveMenu(k,3);
    if(k==mp24::B){screen=Screen::MessageRead;menu=0;}
    if(accept){if(!validNumber(openedMessage.peer)){notify("Sender number unavailable");return;}
      if(menu==0)composeFor(openedMessage.peer);else if(menu==1){dialNumber=openedMessage.peer;screen=Screen::Dial;showResult(phone.dial(dialNumber.c_str(),now));}else editContact(false,openedMessage.peer);}return;
  }
  if(screen==Screen::Chat){
    chatList(false);moveMenu(k,chatCount+1);
    if(k==mp24::B){openChats(chatPeer.c_str());return;}
    if(accept){if(menu==0){if(validNumber(chatPeer.c_str()))composeFor(chatPeer.c_str());else notify("Sender cannot receive replies");}
      else{readMessage=chatRows[menu-1];readOffset=0;char path[112];openedMessageValid=messageRead(readMessage,openedMessage);if(!openedMessageValid){notify(messagesStatus);return;}
      if(!messageMarkRead(openedMessage.id,openedMessage.outgoing))notify(messagesStatus);
      readPhotoSaved=*openedMessage.mmsLocation&&messagePhotoPath(openedMessage.id,path,sizeof(path));screen=Screen::MessageRead;menu=0;}}
    return;
  }
  if(screen==Screen::MessageRead){
    auto* m=openedMessageValid?&openedMessage:nullptr;if(!m){openChats();return;}
    if(k==mp24::B){openChat(m->peer,m->id);return;}
    auto ms=mmsStatus();bool photo=*m->mmsLocation,busy=photo&&ms.id==m->id&&ms.busy;
    bool saved=readPhotoSaved||(ms.id==m->id&&ms.success&&ms.photos);
    if(photo){if(busy)menu=0;else moveMenu(k,2);}
    else{if(k==mp24::Down){auto page=messagePage(m->text,readOffset);if(page.next<strlen(m->text))readOffset=page.next;}if(k==mp24::Up)readOffset=previousMessagePage(m->text,readOffset);}
    auto view=[&](){char path[112];if(phone.state().phonePriority()||fileBusy()||ms.busy){notify("Phone is busy. Try again.");return;}if(!messagePhotoPath(m->id,path,sizeof(path))){readPhotoSaved=false;notify("Download the photo first");return;}if(photoOpen(path)){photoReturn=Screen::MessageRead;screen=Screen::Photo;}else notify("Cannot open this image format");};
    auto download=[&](){if(!mmsStart(phone,m->id,m->mmsLocation))notify(*mmsStatus().message?mmsStatus().message:"Download unavailable. Try again.");};
    if(accept){
      if(photo&&busy)mmsCancel();
      else if(photo&&menu==0){if(saved)view();else download();}
      else if(validNumber(m->peer))composeFor(m->peer);else notify("Sender cannot receive replies");
    }
    // Existing shortcuts remain optional; the visible actions use A/Select.
    if(k==mp24::Right&&photo)view();
    if(k==mp24::Star&&photo&&!busy)download();
    if(k==mp24::D){if(busy)mmsCancel();else{screen=Screen::MessageActions;menu=0;}}
    return;
  }
  if(screen==Screen::Photo){if(k==mp24::B)screen=photoReturn;return;}
  if(screen==Screen::Wallpapers){moveMenu(k,wallpaperCount());if(accept)notify(wallpaperSelect(menu,preferences)?"Wallpaper selected":"Invalid wallpaper / SD error");if(k==mp24::D){wallpaperList();menu=0;}if(k==mp24::B){screen=Screen::Settings;menu=13;}return;}
  if(screen==Screen::Messages){if(k==mp24::Star&&recipient.isEmpty())recipient="+";if(k==mp24::B){if(recipient.length())recipient.remove(recipient.length()-1);else openChats();}if(k==mp24::D){screen=Screen::MessageContacts;menu=0;return;}if(accept){if(validNumber(recipient.c_str())){if(message.length()){screen=Screen::Compose;previousDigit=255;smsCursor=message.length();}else composeFor(recipient.c_str());}else notify("Enter a phone number");}return;}
  if(screen==Screen::Compose){
    if(k==mp24::B){if(smsCursor)message.remove(--smsCursor,1);previousDigit=255;}
    if(k==mp24::Hash){smsUpper=!smsUpper;previousDigit=255;}
    if(k==mp24::Star)previousDigit=255;
    if(k==mp24::Left){if(smsCursor)--smsCursor;previousDigit=255;}
    if(k==mp24::Right){if(smsCursor<message.length())++smsCursor;previousDigit=255;}
    if(k==mp24::D){if(persistDraft()){notify(message.length()?"Draft saved":"Back to conversation");openChat(recipient.c_str());}return;}
    if(accept){if(message.isEmpty()){notify("Write a message first");return;}SmsPdu check;auto result=encodeSms(recipient.c_str(),message.c_str(),check);if(result!=Request::Accepted){showResult(result);return;}screen=Screen::ConfirmSms;previousDigit=255;smsSubmitted=false;}return;}
  if(screen==Screen::ConfirmSms){
    bool pending=smsSubmitted&&phone.state().smsOutcome==Outcome::Pending;
    if(k==mp24::B){if(pending)notify("Sending: please wait");else if(smsSubmitted&&phone.state().smsOutcome==Outcome::Accepted)openChat(submittedPeer.c_str());else{screen=Screen::Compose;smsSubmitted=false;}}
    if(accept){if(smsSubmitted){if(pending)notify("Sending: please wait");else openChat(submittedPeer.c_str());}
      else if(persistDraft()){auto r=messageSend(phone,recipient.c_str(),message.c_str(),now);smsSubmitted=r==Request::Accepted;if(smsSubmitted){smsDraftCleared=false;submittedText=message;submittedPeer=recipient;}showResult(r);}}return;
  }
  if(screen==Screen::Recon){if(accept){browse(0);}if(k==mp24::D){if(radioRunning)radioStop();else startListening();}if(k==mp24::B){screen=Screen::Tools;menu=0;}return;}
  if(screen==Screen::Tools){
    moveMenu(k,20);
    if(accept){switch(menu){
      case 0:startRecon();break;
      case 1:case 2:case 3:radioSetMode(RadioMode::Wifi);if(startListening())browse(menu);else notify("Radio busy; retry shortly");break;
      case 4:radioSetMode(RadioMode::Ble);if(startListening())browse(4);else notify("Radio busy; retry shortly");break;
      case 5:radioSetMode(RadioMode::Wifi);if(startListening())screen=Screen::Channels;break;
      case 6:screen=Screen::Alerts;eventIndex=0;break;
      case 7:case 8:if(storageStatus.recording){captureStop();notify("Capture saved");}else if(startListening()&&captureStart(menu==8))notify(menu==8?"Recording EAPOL":"Recording raw WiFi");else notify("Capture needs working SD");break;
      case 9:screen=Screen::Attacks;menu=0;break;
      case 10:radioSetMode(RadioMode((unsigned(radioMode)+1)%3));break;
      case 11:stopTools();notify("All radio tools stopped");break;
      case 12:screen=Screen::Scanners;menu=0;break;
      case 13:if(startListening())screen=Screen::PacketMonitor;break;
      case 14:stopTools();screen=Screen::Network;menu=0;break;
      case 15:screen=Screen::SavedLists;menu=0;break;
      case 16:screen=Screen::TrackerLiveConfirm;break;case 17:screen=Screen::Mission;menu=0;break;case 18:screen=Screen::Playlist;menu=0;break;case 19:screen=Screen::MacSettings;menu=0;break;
    }}if(k==mp24::B){screen=Screen::Home;menu=0;}return;
  }
  if(screen==Screen::SavedLists){moveMenu(k,6);if(accept){if(menu<3)notify(saveReconList(menu==0?0:menu==1?1:4)?savedListMessage:"SD save failed");
    else if(menu==3){if(saveSsidList()){snprintf(attackOptions.ssidPath,sizeof(attackOptions.ssidPath),"%s",savedListPath);notify("SSID playlist saved & selected");}else notify("SSID save failed");}
    else if(menu==4){stopTools();irBrowsing=false;currentPath="/hackerphone/lists";filePage=0;files();screen=Screen::Files;}
    else{stopTools();for(auto& t:recon.targets)t={};notify("Observation list cleared");}}
    if(k==mp24::B){screen=Screen::Tools;menu=15;}return;}
  if(screen==Screen::Scanners){moveMenu(k,unsigned(ScanProfile::Count));if(accept)chooseScanner(menu);if(k==mp24::B){screen=Screen::Tools;menu=12;}return;}
  if(screen==Screen::PacketMonitor){if(k==mp24::D)handshakePage=!handshakePage;if(k==mp24::Left||k==mp24::Right)radioSetMode(RadioMode((unsigned(radioMode)+1)%3));if(k==mp24::B){screen=Screen::Tools;menu=13;}return;}
  if(screen==Screen::Network){moveMenu(k,11+unsigned(NetworkProbe::Count));if(accept){
    if(menu<=2){networkField=menu;networkEdit=menu==0?networkSsid:menu==1?networkPassword:networkHost;previousDigit=255;networkShowPassword=false;screen=Screen::NetEdit;}
    else if(menu==3)notify(networkJoin(networkSsid.c_str(),networkPassword.c_str())?"Joining network":"Join unavailable; stop tool");
    else if(menu==4){preferences.putString("netssid",networkSsid);preferences.putString("netpass",networkPassword);notify("WiFi profile saved locally");}
    else if(menu==5){networkSsid=preferences.getString("netssid","HackerPhone-Lab");networkPassword=preferences.getString("netpass","");notify("Saved profile loaded");}
    else if(menu==6){networkHost=ipText(networkStatus().gateway);notify("Target set to gateway");}
    else if(menu==9){screen=Screen::NetResults;networkResult=0;}
    else if(menu==10){networkStop();notify("Network tools stopped");}
    else{networkSelection=menu;screen=Screen::NetReview;}
  }if(k==mp24::B){screen=Screen::Tools;menu=14;}return;}
  if(screen==Screen::NetEdit){
    if(k==mp24::B){if(networkEdit.length())networkEdit.remove(networkEdit.length()-1);previousDigit=255;}
    if(k==mp24::Star){if(networkField==2){if(networkEdit.length()<15)networkEdit+='.';}else networkUpper=!networkUpper;previousDigit=255;}
    if(k==mp24::Hash&&networkEdit.length()<(networkField==0?32:networkField==1?63:15)){networkEdit+=' ';previousDigit=255;}
    if((k==mp24::Up||k==mp24::Down)&&networkEdit.length()){unsigned i=networkEdit.length()-1;char c=networkEdit[i];c=k==mp24::Up?(c>=126?32:c+1):(c<=32?126:c-1);networkEdit.setCharAt(i,c);previousDigit=255;}
    if(k==mp24::D)networkShowPassword=!networkShowPassword;
    if(accept){uint32_t ip;uint8_t mac[6];bool ok=true;
      if(networkField==2&&!parseIpv4(networkEdit.c_str(),ip)){notify("Enter a valid IPv4 address");ok=false;}
      if((networkField==3||networkField==4)&&!parseMac(networkEdit.c_str(),mac)){notify("Enter 12 hex digits / MAC");ok=false;}
      if(networkField==5&&(networkEdit.isEmpty()||networkEdit.length()>32)){notify("SSID must be 1-32 bytes");ok=false;}
      if(ok){if(networkField==0)networkSsid=networkEdit;else if(networkField==1)networkPassword=networkEdit;else if(networkField==2)networkHost=networkEdit;
        else if(networkField==3){memcpy(attackOptions.target.bssid,mac,6);attackOptions.target.hasAp=true;attackOptions.target.hasClient=false;}
        else if(networkField==4){memcpy(attackOptions.target.client,mac,6);attackOptions.target.hasClient=true;}
        else if(networkField==7){String destination=currentPath+(currentPath=="/"?"":"/")+networkEdit;notify(fileRename(filePaths[fileIndex].c_str(),destination.c_str())?"Renamed":"Rename unavailable");}else if(networkField==8){String path=currentPath+(currentPath=="/"?"":"/")+networkEdit;notify(safeSdPath(path.c_str())&&path.startsWith("/hackerphone/")&&!SD.exists(path)&&SD.mkdir(path)?"Folder created":"Invalid folder");}else if(networkField==6){if(!ssidAdd(networkEdit.c_str()))notify("Invalid / duplicate / full");}else snprintf(attackOptions.target.ssid,33,"%s",networkEdit.c_str());networkEdit="";if(networkField>=7)files();screen=networkField>=7?Screen::Files:networkField==6?Screen::Playlist:networkField<3?Screen::Network:Screen::AttackConfig;menu=networkField<3?networkField:0;}}return;
  }
  if(screen==Screen::NetReview){if(k==mp24::B){screen=Screen::Network;menu=networkSelection;}if(accept){bool ok=false;if(!phone.state().phonePriority())ok=networkSelection==7||networkSelection==8?networkHotspot(networkSsid.c_str(),networkPassword.c_str(),networkSelection==8):networkProbe(NetworkProbe(networkSelection-11),networkHost.c_str());
      if(ok){screen=Screen::NetResults;networkResult=0;}else notify("Needs connection / idle tool");}return;}
  if(screen==Screen::NetResults){auto s=networkStatus();if(s.rows){if(k==mp24::Down||k==mp24::Right)networkResult=(networkResult+1)%s.rows;if(k==mp24::Up||k==mp24::Left)networkResult=(networkResult+s.rows-1)%s.rows;}
    if(k==mp24::D)networkCancelProbe();if(k==mp24::Hash)notify(networkSaveResults()?"Results saved to SD":"Stop scan / check SD");if(k==mp24::B){screen=Screen::Network;menu=9;}return;}
  if(screen==Screen::Targets){
    if(k==mp24::Down||k==mp24::Right)nextTarget(1);if(k==mp24::Up||k==mp24::Left)nextTarget(-1);
    if(k==mp24::Hash&&targetVisible(recon.targets[targetIndex])){recon.targets[targetIndex].marked=!recon.targets[targetIndex].marked;notify(recon.targets[targetIndex].marked?"Marked / retained":"Unmarked");}
    if(targetVisible(recon.targets[targetIndex])){if(accept){auto& t=recon.targets[targetIndex];
      if(targetShortcut==SecurityAction::Sound)screen=Screen::TrackerConfirm;
      else if(targetShortcut==SecurityAction::Replay){if(t.fresh(now)&&t.addressType==1&&validLegacyAdvert(t.advert,t.advertSize)){pendingLab=LabMode::BleIdentityReplay;screen=Screen::LabConfirm;}else notify("Needs live random BLE MAC");}
      else if(targetShortcut==SecurityAction::Gatt){trackerLiveStop();attackStop();labStop();if(t.ble&&t.fresh(now)&&gattConnect(t.mac,t.addressType)){screen=Screen::Gatt;gattIndex=0;}else notify("Choose a live BLE device");}
      else if(targetShortcut==SecurityAction::Details){detailPage=2;screen=Screen::TargetInfo;}
      else if(targetShortcut==SecurityAction::Client){if(attackSelectClient(targetIndex)){screen=Screen::AttackConfig;menu=1;notify("Client selected");}else notify("Select AP first, then client");}
      else if(targetShortcut==SecurityAction::Targets){if(attackSelectAp(targetIndex)){screen=Screen::AttackConfig;menu=0;notify("AP selected");}else notify("Choose a live AP");}
      else{recon.selected=targetIndex;screen=Screen::Hunt;}}if(k==mp24::D){screen=Screen::TargetTools;menu=0;}}
    if(k==mp24::B){screen=Screen::Tools;menu=0;recon.pinned=-1;}return;
  }
  if(screen==Screen::TargetTools){
    moveMenu(k,13);auto& t=recon.targets[targetIndex];
    if(accept){switch(menu){case 0:recon.selected=targetIndex;screen=Screen::Hunt;break;
      case 1:trackerLiveStop();attackStop();labStop();if(t.ble&&t.fresh(now)&&gattConnect(t.mac,t.addressType)){screen=Screen::Gatt;gattIndex=0;}else notify("Choose a live BLE device");break;
      case 2:if(t.ble&&validLegacyAdvert(t.advert,t.advertSize)){pendingLab=LabMode::BleReplay;screen=Screen::LabConfirm;}else notify("Needs complete <=31B advert");break;
      case 3:detailPage=0;screen=Screen::TargetInfo;break;case 4:detailPage=1;screen=Screen::TargetInfo;break;
      case 5:if(attackSelectAp(targetIndex)){screen=Screen::Attacks;menu=0;notify("AP copied to attack target");}else notify("Choose a live WiFi AP");break;
      case 6:if(attackSelectClient(targetIndex)){screen=Screen::Attacks;menu=0;notify("Client target selected");}else notify("Needs client of chosen AP");break;
      case 7:if(t.ble&&t.fresh(now)){screen=Screen::TrackerConfirm;}else notify("Select a live BLE tracker");break;
      case 8:if(!t.ble&&t.accessPoint&&*t.name){networkSsid=t.name;stopTools();screen=Screen::Network;menu=1;}else notify("Select an AP with SSID");break;
      case 9:if(t.ble&&t.addressType==1&&t.fresh(now)&&validLegacyAdvert(t.advert,t.advertSize)){pendingLab=LabMode::BleIdentityReplay;screen=Screen::LabConfirm;}else notify("Needs live random BLE MAC");break;
      case 10:if(!t.ble&&t.probe&&*t.name){networkSsid=t.name;networkPassword="";stopTools();networkSelection=8;screen=Screen::NetReview;}else notify("Select a named WiFi probe");break;
      case 11:case 12:if(!t.ble&&t.accessPoint&&t.fresh(now)){captureStop();radioMode=RadioMode::Wifi;channelLock=t.channel;bool ok=startListening()&&captureStart(menu==12,t.mac);notify(ok?"Recording selected AP":"Capture unavailable");}else notify("Select a live AP");break;}}
    if(k==mp24::B)screen=Screen::Targets;return;
  }
  if(screen==Screen::TrackerLiveConfirm){if(k==mp24::B){screen=Screen::Tools;menu=16;}if(accept){if(!phone.state().phonePriority()&&trackerLiveStart(15))screen=Screen::TrackerLiveRun;else notify("Stop other radio tools first");}return;}
  if(screen==Screen::TrackerLiveRun){if(k==mp24::B||accept){trackerLiveStop();screen=Screen::Tools;menu=16;}return;}
  if(screen==Screen::TrackerConfirm){if(k==mp24::B)screen=Screen::TargetTools;if(accept){auto& t=recon.targets[targetIndex];attackStop();labStop();networkStop();if(t.fresh(now)&&!phone.state().phonePriority()&&gattTrackerSound(t.mac,t.addressType)){screen=Screen::Gatt;gattIndex=0;}else notify("Tracker unavailable / busy");}return;}
  if(screen==Screen::TargetInfo){if(k==mp24::Right)detailPage=(detailPage+1)%5;if(k==mp24::Left)detailPage=(detailPage+4)%5;if(k==mp24::B)screen=Screen::TargetTools;return;}
  if(screen==Screen::Hunt){if(k==mp24::B){recon.selected=-1;screen=Screen::Targets;}return;}
  if(screen==Screen::Channels){if(k==mp24::Left)channelLock=channelLock?channelLock-1:11;if(k==mp24::Right)channelLock=(channelLock+1)%12;if(k==mp24::B){screen=Screen::Tools;menu=5;}return;}
  if(screen==Screen::Alerts){unsigned count=std::min<uint32_t>(16,recon.eventCount);if(count&&(k==mp24::Down||k==mp24::Right))eventIndex=(eventIndex+1)%count;if(count&&(k==mp24::Up||k==mp24::Left))eventIndex=(eventIndex+count-1)%count;if(k==mp24::B){screen=Screen::Tools;menu=6;}return;}
  if(screen==Screen::Gatt){
    auto g=gattStatus();if(g.rows&&(k==mp24::Down||k==mp24::Right))gattIndex=(gattIndex+1)%g.rows;if(g.rows&&(k==mp24::Up||k==mp24::Left))gattIndex=(gattIndex+g.rows-1)%g.rows;
    GattRow row;if(gattRow(gattIndex,row)&&!g.busy){if(accept&&!gattRead(row.handle))notify("GATT queue busy");if(k==mp24::D&&!gattSubscribe(row.handle,!(row.flags&32)))notify("GATT queue busy");}
    if(k==mp24::Hash)notify(saveGatt()?"GATT tree saved to SD":"SD save failed");
    if(k==mp24::B){gattStop();screen=Screen::TargetTools;}return;
  }
  if(screen==Screen::Attacks){
    constexpr unsigned modes=unsigned(AttackMode::Count);moveMenu(k,modes+3);
    if(accept){if(unsigned(menu)<modes){pendingAttack=AttackMode(menu);screen=Screen::AttackConfirm;}else if(unsigned(menu)==modes){screen=Screen::AttackConfig;menu=0;}else if(unsigned(menu)==modes+1){screen=Screen::Lab;menu=0;}else{attackStop();labStop();notify("Transmission stopped");}}
    if(k==mp24::B){attackStop();screen=Screen::Tools;menu=9;}return;
  }
  if(screen==Screen::AttackConfig){moveMenu(k,12);if(accept){auto& t=attackOptions.target;switch(menu){
    case 0:case 1:case 2:networkField=menu+3;networkEdit=menu==0?macText(t.bssid):menu==1?macText(t.client):String(t.ssid);previousDigit=255;screen=Screen::NetEdit;break;
    case 3:t.channel=t.channel%11+1;break;case 4:t.destinationChannel=t.destinationChannel%11+1;break;
    case 5:t.hasClient=false;memset(t.client,0,6);break;case 6:notify(attackListAdd()?"Target copied into list":"Invalid target / list full");break;
    case 7:attackOptions.useList=!attackOptions.useList;break;case 8:attackListClear();notify("Attack list cleared");break;case 9:notify((String("Added clients: ")+attackListObservedClients()).c_str());break;case 10:notify(attackListCount()&&attackListRemove(attackListCount()-1)?"Removed last target":"List is empty");break;case 11:notify((String("Marked targets added: ")+markedAttackTargets()).c_str());break;
  }}if(k==mp24::B){screen=Screen::Attacks;menu=unsigned(AttackMode::Count);}return;}
  if(screen==Screen::AttackConfirm){
    if(k==mp24::Hash)attackOptions.useList=!attackOptions.useList;
    if(k==mp24::Left)attackOptions.durationSeconds=attackOptions.durationSeconds<=5?60:attackOptions.durationSeconds-5;
    if(k==mp24::Right)attackOptions.durationSeconds=attackOptions.durationSeconds>=60?5:attackOptions.durationSeconds+5;
    if(k==mp24::D){auto& rate=attackOptions.packetsPerSecond;rate=rate<10?10:rate<25?25:rate<50?50:rate<100?100:1;}
    if(accept){if(phone.state().phonePriority())notify("Phone session has priority");else if(attackStart(pendingAttack))screen=Screen::AttackRun;else notify(attackStatus.message);}
    if(k==mp24::B){screen=Screen::Attacks;menu=unsigned(pendingAttack);}return;
  }
  if(screen==Screen::AttackRun){if(k==mp24::B||accept){attackStop();screen=Screen::Attacks;menu=unsigned(pendingAttack);}return;}
  if(screen==Screen::Lab){moveMenu(k,3);if(accept){if(menu==2)labStop();else{pendingLab=menu==0?LabMode::WifiBeacon:LabMode::BleBeacon;screen=Screen::LabConfirm;}}if(k==mp24::B){labStop();screen=Screen::Attacks;menu=0;}return;}
  if(screen==Screen::LabConfirm){if(accept){attackStop();auto& t=recon.targets[targetIndex];bool ok=!phone.state().phonePriority()&&labStart(pendingLab,channelLock?channelLock:1,t.advert,t.advertSize,t.mac,t.addressType);screen=Screen::Lab;menu=2;notify(ok?"Transmission started":"Could not start test");}if(k==mp24::B)screen=Screen::Lab;return;}
  if(screen==Screen::Infrared){
    moveMenu(k,6);
    if(accept){switch(menu){
      case 0:if(!phone.state().phonePriority()&&irLearn())screen=Screen::IrSignal;else notify(irStatus.message);break;
      case 1:if(irDirectories()){irBrowsing=true;currentPath="/hackerphone/ir";filePage=0;files();screen=Screen::Files;}else notify(irStatus.message);break;
      case 2:screen=Screen::IrSignal;break;
      case 3:{uint32_t hz=irFrequency();irSetFrequency(hz==36000?38000:hz==38000?40000:hz==40000?56000:36000);break;}
      case 4:notify(irSave()?"Signal saved on SD":irStatus.message);break;
      case 5:irStop();break;
    }}if(k==mp24::B){irStop();screen=Screen::Home;menu=4;}return;
  }
  if(screen==Screen::IrSignal){
    if(k==mp24::B){irStop();screen=Screen::Infrared;menu=0;return;}
    if(irBusy()){if(accept)irStop();return;}
    if(accept&&!phone.state().phonePriority())irSend();if(k==mp24::D)irSave();
    if(k==mp24::Right)irNext();if(k==mp24::Left)irPrevious();return;
  }
  if(screen==Screen::Tones){moveMenu(k,11);if(accept||k==mp24::Left||k==mp24::Right){if(menu<4){if(accept)tonePreview(menu);else {toneEnabled^=1u<<menu;tonesSave();}}
    else if(menu==4){toneVolume=std::max(0,std::min(100,int(toneVolume)+(k==mp24::Left?-5:5)));tonesSave();}
    else if(menu<9){String path=String("/hackerphone/tones/")+(menu==5?"call":menu==6?"sms":menu==7?"recon":"tool")+".rtttl";notify(toneLoad(menu-5,path.c_str())?"RTTTL loaded from SD":"Missing or invalid RTTTL");}
    else if(menu==9){for(unsigned i=0;i<4;++i)toneReset(i);notify("Retro defaults restored");}else musicStop();}
    if(k==mp24::B){screen=Screen::Settings;menu=11;}return;}
  if(screen==Screen::FileActions){moveMenu(k,8);if(k==mp24::D&&fileBusy()){fileCancel();notify("File operation cancelled");}if(accept){if(menu==0){networkField=7;networkEdit=fileNames[fileIndex];previousDigit=255;screen=Screen::NetEdit;}
    else if(menu==1){String destination=filePaths[fileIndex]+".copy";notify(fileCopy(filePaths[fileIndex].c_str(),destination.c_str())?"Copy started": "Copy unavailable");}
    else if(menu==2)screen=Screen::TrashConfirm;else if(menu==3){networkField=8;networkEdit="";previousDigit=255;screen=Screen::NetEdit;}
    else if(menu==7){notify(!phone.state().phonePriority()&&!fileBusy()&&!mmsStatus().busy&&wallpaperFromJpeg(filePaths[fileIndex].c_str(),preferences)?"Photo wallpaper selected":"Needs baseline JPEG <=1 MB");}else if(menu==4)notify(fileBackupSpiffs()?"Backup started (read only)":"Backup unavailable");else {uploadChoice=menu-5;screen=Screen::UploadReview;}}if(k==mp24::B)screen=Screen::Files;return;}
  if(screen==Screen::UploadReview){if(k==mp24::B)screen=Screen::FileActions;if(accept)notify(uploadStart(uploadChoice,filePaths[fileIndex].c_str())?"Upload started":uploadStatus().message);if(k==mp24::D)uploadCancel();return;}
  if(screen==Screen::TrashConfirm){if(k==mp24::B)screen=Screen::FileActions;if(accept){notify(fileTrash(filePaths[fileIndex].c_str())?"Moved to SD trash":"Move unavailable");files();screen=Screen::Files;}return;}
  if(screen==Screen::Playlist){moveMenu(k,7);if(k==mp24::Left&&ssidCount())playlistIndex=(playlistIndex+ssidCount()-1)%ssidCount();if(k==mp24::Right&&ssidCount())playlistIndex=(playlistIndex+1)%ssidCount();if(accept){switch(menu){
    case 0:networkField=6;networkEdit="";previousDigit=255;screen=Screen::NetEdit;break;
    case 1:notify(ssidRemove(playlistIndex)?"SSID removed":"List empty");if(playlistIndex>=ssidCount())playlistIndex=0;break;
    case 2:notify(ssidGenerate(std::min(10u,64-ssidCount()))?"Generated up to 10 SSIDs":"List full");break;
    case 3:notify(ssidSave()?"Saved / beacon list selected":"Save failed");break;
    case 4:notify(ssidLoad(attackOptions.ssidPath)?"Playlist loaded":"Select a text file first");break;
    case 5:for(auto& t:recon.targets)if(t.used&&!t.ble&&(t.accessPoint||t.probe))ssidAdd(t.name);notify("Observed SSIDs added");break;
    case 6:ssidClear();playlistIndex=0;notify("Editor cleared");break;}}
    if(k==mp24::B){screen=Screen::Tools;menu=18;}return;
  }
  if(screen==Screen::Mission){moveMenu(k,6);if(accept){if(menu<3){stopTools();if(logging){session.flush();session.close();logging=false;}notify(missionStart(menu)?"Mission started": "Mission needs idle radio/SD");}
    else if(menu==3){missionStop();notify(mission.message);}else if(menu==4){currentPath="/hackerphone/missions";irBrowsing=musicBrowsing=false;filePage=0;files();screen=Screen::Files;}else notify(targetsJsonSave()?"Marauder JSON saved":"Export failed");}
    if(k==mp24::B){screen=Screen::Tools;menu=17;}return;
  }
  if(screen==Screen::MacSettings){moveMenu(k,6);if(accept){bool ok=false;if(menu<2)ok=radioRandomMac(menu==0);else if(menu<4)ok=radioMac(menu==2,nullptr);else{auto& t=recon.targets[targetIndex];if(t.used&&!t.ble)ok=radioMac(menu==4,t.mac);}notify(ok?"MAC applied until reboot":"Stop network/radio first");}if(k==mp24::B){screen=Screen::Tools;menu=19;}return;}
  if(screen==Screen::Music){
    if(accept){auto m=musicStatus();if(m.busy)musicPause();else if(*m.path)musicPlay(m.path);}if(k==mp24::D){musicStop();nextMusic=0;}
    if(k==mp24::Left||k==mp24::Right){musicStop();nextMusic=k==mp24::Left?-1:1;}
    if(k==mp24::Hash){musicRepeat(!musicStatus().repeat);preferences.putBool("repeat",musicStatus().repeat);}
    if(k==mp24::Up){musicBrowsing=true;irBrowsing=false;currentPath="/hackerphone/music";if(!SD.exists(currentPath))SD.mkdir(currentPath);filePage=0;files();screen=Screen::Files;}
    if(k==mp24::B){screen=Screen::Home;menu=8;}return;
  }
  if(screen==Screen::Leds){moveMenu(k,16);if(accept||k==mp24::Left||k==mp24::Right){
    if(menu==0)ledSettings.pattern=LedPattern((unsigned(ledSettings.pattern)+1)%unsigned(LedPattern::Count));
    else if(menu==1)ledSettings.brightness=uint8_t(std::max(0,std::min(255,int(ledSettings.brightness)+(k==mp24::Left?-16:16))));
    else if(menu==2)ledsTest(now);else if(menu<7)ledSettings.notifications^=1u<<(menu-3);
    else if(menu==7)ledSettings.mask=ledSettings.mask?0:255;else ledSettings.mask^=1u<<(menu-8);
    ledsSave();}if(k==mp24::B){screen=Screen::Settings;menu=8;}return;
  }
  if(screen==Screen::Files){
    if(fileLoading&&k!=mp24::B)return;
    if(k==mp24::Hash&&fileCount){if(logging){session.flush();session.close();logging=false;}screen=Screen::FileActions;menu=0;return;}
    if(k==mp24::D&&fileCount&&!fileDirs[fileIndex]&&fileNames[fileIndex].endsWith(".txt")&&filePaths[fileIndex].startsWith("/hackerphone/")&&filePaths[fileIndex].length()<sizeof(attackOptions.ssidPath)){
      snprintf(attackOptions.ssidPath,sizeof(attackOptions.ssidPath),"%s",filePaths[fileIndex].c_str());notify("SSID playlist selected");return;}
    if(k==mp24::Down&&fileCount)fileIndex=(fileIndex+1)%fileCount;if(k==mp24::Up&&fileCount)fileIndex=(fileIndex+fileCount-1)%fileCount;
    if(k==mp24::Left&&filePage){--filePage;files();}if(k==mp24::Right&&fileMore){++filePage;files();}
    if(k==mp24::B){if(musicBrowsing&&currentPath=="/hackerphone/music"){screen=Screen::Music;musicBrowsing=false;}else if(irBrowsing&&currentPath=="/hackerphone/ir"){screen=Screen::Infrared;menu=1;}else if(currentPath=="/"){screen=Screen::Home;menu=0;}else{int slash=currentPath.lastIndexOf('/');currentPath=slash<=0?"/":currentPath.substring(0,slash);filePage=0;files();}}
    if(accept&&fileCount){if(fileDirs[fileIndex]){currentPath=filePaths[fileIndex];filePage=0;files();}else if(fileNames[fileIndex].endsWith(".mp3")||fileNames[fileIndex].endsWith(".MP3")){if(musicPlay(filePaths[fileIndex].c_str())){screen=Screen::Music;musicBrowsing=false;}else notify("Stop current track first");}else if(fileNames[fileIndex].endsWith(".jpg")||fileNames[fileIndex].endsWith(".jpeg")||fileNames[fileIndex].endsWith(".JPG")||fileNames[fileIndex].endsWith(".JPEG")||fileNames[fileIndex].endsWith(".png")||fileNames[fileIndex].endsWith(".PNG")){if(!phone.state().phonePriority()&&!fileBusy()&&!mmsStatus().busy&&photoOpen(filePaths[fileIndex].c_str())){photoReturn=Screen::Files;screen=Screen::Photo;}else notify("Unsupported photo / busy");}else if(fileNames[fileIndex].endsWith(".json")){stopTools();if(targetsJsonLoad(filePaths[fileIndex].c_str()))browse(0);else notify("Not a valid AP list JSON");}else if(fileNames[fileIndex].endsWith(".hpl")){stopTools();if(loadReconList(filePaths[fileIndex].c_str()))browse(0);notify(savedListMessage);}else if(irBrowsing&&fileNames[fileIndex].endsWith(".ir")){irOpen(filePaths[fileIndex].c_str());screen=Screen::IrSignal;}else{previewOffset=0;previewFile();}}return;
  }
  if(screen==Screen::FileView){if(k==mp24::B)screen=Screen::Files;if((k==mp24::Right||k==mp24::Down)&&previewOffset+168<previewSize){previewOffset+=168;previewFile();}if((k==mp24::Left||k==mp24::Up)&&previewOffset){previewOffset-=168;previewFile();}return;}
  if(screen==Screen::CellularPassword){if(k==mp24::B||accept){screen=Screen::Cellular;menu=4;}return;}
  if(screen==Screen::Cellular){moveMenu(k,10);if(k==mp24::B){screen=Screen::Settings;menu=12;return;}if(accept){
    if(menu==0)notify(cellularStart(phone)?"Starting cellular data":"Busy / not registered");
    else if(menu==1){if(cellularShare){cellularShare=false;networkStop();notify("Hotspot off");}else notify(startCellHotspot()?"Starting HackerPhone-4G":"Start data first / busy");}
    else if(menu==2){cellularShare=false;networkStop();cellularStop();notify("Stopping cellular data");}
    else if(menu==3)notify(cellularTest()?"Testing internet...":"Start cellular data first");
    else if(menu==4)screen=Screen::CellularPassword;
    else if(cellularOwnsModem())notify("Stop cellular data first");
    else showResult(phone.configure(menu==5?"MINT":menu==6?"AUTO":menu==7?"IMS_ON":menu==8?"PCM16K":"RESTART",now));
  }return;}
  if(screen==Screen::Settings){
    moveMenu(k,14);
    if(accept){switch(menu){case 0:setTheme(themeIndex+1);break;case 1:if(radioRunning)radioStop();else startListening();break;
      case 2:radioSetMode(RadioMode((unsigned(radioMode)+1)%3));break;case 3:channelLock=(channelLock+1)%12;break;
      case 4:if(logging){session.flush();session.close();logging=false;}else if(!startLog())notify("SD log unavailable");break;case 5:phone.begin(now);break;case 6:radioSetBleActive(!bleActiveScan);preferences.putBool("bleactive",bleActiveScan);break;case 7:screen=Screen::Music;break;case 8:screen=Screen::Leds;menu=0;break;case 9:notify(musicTone()?"Audio test playing":"Stop current track first");break;case 10:locked=true;mp24::backlight(false);break;case 11:screen=Screen::Tones;menu=0;break;case 12:screen=Screen::Cellular;menu=0;break;case 13:wallpaperList();screen=Screen::Wallpapers;menu=0;break;}}
    if(k==mp24::B){screen=Screen::Home;menu=0;}return;
  }
  if(k==mp24::B)screen=Screen::Home;
}
static void render(uint32_t now){
  auto& f=mp24::frame;
  if(shuttingDown){header("POWER OFF");text(12,49,"Saving and stopping...");text(12,68,"Release red button",theme().accent);text(12,90,"USB may keep power on",theme().muted);mp24::present();return;}
  if(locked){f.fillSprite(TFT_BLACK);text(56,42,"LOCKED",theme().accent);text(14,65,"Tap red button to wake");if(volumeAt&&uint32_t(now-volumeAt)<1500)text(45,86,String("Volume ")+musicStatus().volume+"%");mp24::present();return;}
  if(screen==Screen::Home){
    header("HACKERPHONE");wallpaperDraw(now);f.fillRect(0,30,79,86,theme().background);if(wallpaperMode()<2)homeLogo(wallpaperMode()==0);
    static const char* names[]={"Phone","Contacts","Messages","Security","Infrared","SD files","Settings","Hardware","Music"};
    for(int row=0,first=menu/6*6;row<6&&first+row<9;++row){int i=first+row;if(i==menu)f.fillRoundRect(2,33+row*13,75,12,2,theme().selection);else f.fillRect(2,33+row*13,75,12,theme().background);text(5,35+row*13,names[i]);}
    footer("A:Open  C:Home");
  }else if(screen==Screen::Dial){header("PHONE");int found=contacts.find(dialNumber.c_str());text(5,35,found>=0?contacts.at(found)->name:"Number (* for +)",theme().muted);wrap(5,49,dialNumber,24,2);auto v=voiceStatus();text(5,82,phone.state().call==Call::Idle?"Ready to call":phone.state().call==Call::Active?"Call connected":phone.state().call==Call::Ending?"Ending call...":"Calling...",theme().accent);text(5,97,*phone.state().error?String(phone.state().error).substring(0,25):v.errors?"Voice audio error":v.active?"Voice bridge active":"D:Back  #:Save number",v.errors?TFT_ORANGE:theme().muted);footer(phone.state().call!=Call::Idle?"B:End call":dialNumber.isEmpty()?"A:Contacts  B:Back":"A:Call  B:Erase");}
  else if(screen==Screen::Contacts){header("CONTACTS");int first=menu/6*6;for(int row=0;row<6&&first+row<=int(contacts.count());++row){int i=first+row;if(i==menu)f.fillRoundRect(2,33+row*13,156,12,2,theme().selection);text(5,35+row*13,i?contacts.at(i-1)->name:"+ Add contact",i?TFT_WHITE:theme().accent);}footer(contactsReady?String(contacts.count())+"/64  A:Open B:Back":"Storage needs recovery");}
  else if(screen==Screen::ContactView){header("CONTACT");const auto* c=contacts.at(contactIndex);if(c){text(5,34,c->name,theme().accent);text(5,48,c->number);static const char* actions[]={"Call","Text message","Edit","Delete"};for(int i=0;i<4;++i){if(i==menu)f.fillRect(2,65+i*12,156,12,theme().selection);text(5,66+i*12,actions[i]);}}footer("A:Choose B:Contacts");}
  else if(screen==Screen::ContactName){header("CONTACT NAME");wrap(5,38,contactName,24,2);text(5,69,contactUpper?"ABC multi-tap":"abc multi-tap",theme().accent);text(5,86,"*:Case #:Next B:Erase",theme().muted);text(5,101,"24 letters / D:Cancel",theme().muted);footer("A:Number  C:Home");}
  else if(screen==Screen::ContactNumber){header("CONTACT NUMBER");text(5,36,contactName,theme().accent);wrap(5,52,contactNumber,24,2);text(5,86,"* starts a + number",theme().muted);text(5,101,"D:Name  B:Erase",theme().muted);footer("A:Save contact C:Cancel");}
  else if(screen==Screen::ContactDelete){header("DELETE CONTACT");const auto* c=contacts.at(contactIndex);if(c){wrap(5,40,c->name,24,2);text(5,70,c->number);}text(5,94,"Remove saved contact?",TFT_ORANGE);footer("A:Delete B:Keep");}
  else if(screen==Screen::Messages){header("NEW MESSAGE");text(5,35,"To (* for +)",theme().muted);wrap(5,49,recipient,24,2);text(5,87,"D:Choose a contact",theme().muted);text(5,99,"B:Erase / Back",theme().muted);footer("A:Write  C:Home");}
  else if(screen==Screen::Compose){header("WRITE MESSAGE");text(5,34,peerName(recipient.c_str()).substring(0,24),theme().accent);unsigned firstLine=smsCursor/24>=4?smsCursor/24-3:0;wrap(5,48,message.substring(firstLine*24),24,4);if(now%1000<650)f.drawFastHLine(5+(smsCursor%24)*6,56+(smsCursor/24-firstLine)*10,5,theme().accent);text(5,94,String(smsUpper?"ABC":"abc")+"  "+message.length()+"/160  #:Case",theme().muted);text(5,104,"D:Back/save  L/R:Move",theme().muted);footer("A:Review B:Delete");}
  else if(screen==Screen::PhoneMenu){header("PHONE");String items[]={"Dial number","Contacts","Recent calls ("+String(recentCalls.count())+")"};menuRows(items,3);footer("A:Select B:Back");}
  else if(screen==Screen::RecentCalls){
    header("RECENT CALLS");int first=menu/3*3;
    if(!recentCalls.count()){text(5,45,"No recent calls");text(5,65,"New calls appear here",theme().muted);}
    for(int row=0;row<3&&first+row<int(recentCalls.count());++row){int i=first+row;auto* call=recentCalls.at(recentCalls.count()-1-i);if(i==menu)f.fillRect(2,32+row*27,156,26,theme().selection);
      text(5,34+row*27,*call->peer?peerName(call->peer).substring(0,24):"Private number");text(5,46+row*27,String(callKind(call->kind))+(call->seconds?"  "+String(call->seconds)+" sec":""),call->kind==CallKind::Missed?TFT_ORANGE:theme().muted);}
    footer("A:Options B:Back");
  }
  else if(screen==Screen::RecentCallView){header("CALL DETAILS");auto* call=recentCalls.at(recentIndex);if(call){text(5,34,peerName(call->peer).substring(0,24));text(5,47,callKind(call->kind),theme().muted);const char* names[]={"Call","Text message","Save number"};for(int i=0;i<3;++i){if(i==menu)f.fillRect(2,66+i*15,156,14,theme().selection);text(5,68+i*15,names[i]);}}footer("A:Select B:Back");}
  else if(screen==Screen::Drafts){header("SAVED DRAFTS");int first=menu/3*3;
    if(!drafts.count()){text(5,45,"No saved drafts");text(5,65,"Writing saves a draft",theme().muted);}
    for(int row=0;row<3&&first+row<int(drafts.count());++row){int i=first+row;auto* d=drafts.at(i);if(i==menu)f.fillRect(2,32+row*27,156,26,theme().selection);text(5,34+row*27,*d->peer?peerName(d->peer).substring(0,24):"Choose recipient");text(5,46+row*27,String(d->text).substring(0,24),theme().muted);}footer("A:Continue B:Back");
  }
  else if(screen==Screen::MessageActions){header("MESSAGE OPTIONS");String items[]={"Reply","Call sender","Save number"};menuRows(items,3);footer("A:Select B:Back");}
  else if(screen==Screen::Chats){
    header("MESSAGES");chatList(true);int first=menu/3*3;
    for(int row=0;row<3&&first+row<int(chatCount+3);++row){int i=first+row;if(i==menu)f.fillRoundRect(2,32+row*27,156,26,2,theme().selection);
      auto* m=i>0&&i<=int(chatCount)?messageAt(chatRows[i-1]):nullptr;
      String label=i==0?"+ New message":m?peerName(m->peer):i==int(chatCount)+1?"Saved drafts ("+String(drafts.count())+")":"Check new messages";
      String detail=i==0?"Choose contact or number":m?(chatUnread[i-1]?String(chatUnread[i-1])+" new: ":m->outgoing?"Me: ":"")+(m->photo?String("[Photo]"):String(m->preview)):i==int(chatCount)+1?"Continue writing":messagesReady()?String(messagesCount())+" stored / latest 1024":"Loading from SD...";
      text(5,34+row*27,label.substring(0,24));text(5,46+row*27,detail.substring(0,24),m&&chatUnread[i-1]?theme().accent:theme().muted);}
    footer(messagesReady()?"A:Open B:Back":"Loading messages...");
  }
  else if(screen==Screen::MessageContacts){
    header("SEND MESSAGE TO");int first=menu/6*6;
    for(int row=0;row<6&&first+row<=int(contacts.count());++row){int i=first+row;if(i==menu)f.fillRoundRect(2,33+row*13,156,12,2,theme().selection);text(5,35+row*13,i?contacts.at(i-1)->name:"Enter phone number");}
    footer("A:Select B:Back");
  }
  else if(screen==Screen::Chat){
    header(peerName(chatPeer.c_str()).c_str());chatList(false);int first=menu/6*6;
    for(int row=0;row<6&&first+row<int(chatCount+1);++row){int i=first+row;if(i==menu)f.fillRect(2,33+row*13,156,12,theme().selection);auto* m=i?messageAt(chatRows[i-1]):nullptr;
      text(5,35+row*13,m?(String(m->outgoing?"Me: ":m->unread?"* ":"")+(m->photo?"[Photo]":m->preview)).substring(0,24):"+ Write reply",m&&m->outgoing?theme().accent:TFT_WHITE);}
    footer("A:Select B:Back");
  }
  else if(screen==Screen::Photo){header("PHOTO");photoDraw();footer("B:Back C:Home");}
  else if(screen==Screen::MessageRead){
    auto* m=openedMessageValid?&openedMessage:nullptr;header(m?peerName(m->peer).c_str():"MESSAGE");
    if(m){text(5,34,m->outgoing?smsState(m->status):String(m->time).substring(0,24),theme().muted);
      if(*m->mmsLocation){auto ms=mmsStatus();bool saved=readPhotoSaved||(ms.id==m->id&&ms.success&&ms.photos);bool busy=ms.id==m->id&&ms.busy;
        text(5,49,"PHOTO MESSAGE",theme().accent);
        if(busy){
          text(5,64,ms.expected?"Downloading photo...":"Connecting to LTE...");text(5,76,String(ms.bytes/1024)+" KB"+(ms.expected?" / "+String(ms.expected/1024)+" KB":""),theme().muted);
          f.drawRect(5,88,150,5,theme().grid);if(ms.expected)f.fillRect(6,89,std::min<unsigned>(148,uint64_t(ms.bytes)*148/ms.expected),3,theme().accent);
          f.fillRoundRect(2,99,156,13,2,theme().selection);text(5,102,"Cancel download");
        }else{
          if(saved)text(5,64,"Saved on your SD card");
          else if(ms.id==m->id&&*ms.message)wrap(5,61,ms.message,24,2);
          else{text(5,64,"Ready to download");text(5,76,"Uses mobile data",theme().muted);}
          for(int row=0;row<2;++row){if(row==menu)f.fillRoundRect(2,85+row*14,156,13,2,theme().selection);text(5,88+row*14,row?"Reply":saved?"View photo":ms.id==m->id&&*ms.message?"Try download again":"Download photo");}
        }
        footer("A:Select B:Back D:More");
      }else{auto page=messagePage(m->text,readOffset);for(unsigned i=0;i<5;++i)text(5,47+i*10,page.lines[i]);text(5,100,m->parts>1?String("Part ")+m->part+"/"+m->parts+"  D:Options":page.next<strlen(m->text)?"Down:More  D:Options":"D:Options",theme().muted);footer("A:Reply B:Back Up/Dn:Read");}
    }
  }
  else if(screen==Screen::Wallpapers){header("WALLPAPER");int first=menu/6*6;for(int row=0;row<6&&first+row<int(wallpaperCount());++row){int i=first+row;if(i==menu)f.fillRect(2,33+row*13,156,12,theme().selection);text(5,35+row*13,wallpaperName(i).substring(0,24));}footer("A:Set D:Refresh B:Back");}
  else if(screen==Screen::ConfirmSms){
    const auto outcome=phone.state().smsOutcome;bool sent=smsSubmitted&&outcome==Outcome::Accepted,pending=smsSubmitted&&outcome==Outcome::Pending;
    header(sent?"MESSAGE SENT":pending?"SENDING SMS":"REVIEW SMS");text(5,34,peerName((smsSubmitted?submittedPeer:recipient).c_str()).substring(0,24));wrap(5,48,smsSubmitted?submittedText:message,24,4);
    text(5,96,!smsSubmitted?"A sends this message":smsState(outcome),sent?theme().accent:TFT_ORANGE);
    footer(pending?"Sending: please wait":sent?"A:Done B:Back":smsSubmitted?"A:Back B:Edit":"A:Send B:Edit");
  }
  else if(screen==Screen::Recon){
    header("RECON / RSSI RADAR");f.fillRect(0,30,160,86,theme().radar);
    for(int r:{14,28,40})f.drawCircle(80,73,r,theme().grid);f.drawFastHLine(38,73,85,theme().grid);f.drawFastVLine(80,32,82,theme().grid);
    float sweep=float(now%4000)*6.2831853f/4000;
    for(unsigned trail=1;trail<5;++trail){float a=sweep-trail*.09f;f.drawLine(80,73,80+40*cosf(a),73+40*sinf(a),theme().grid);}
    f.drawLine(80,73,80+40*cosf(sweep),73+40*sinf(sweep),theme().sweep);
    unsigned plotted=0;for(auto& t:recon.targets)if(t.fresh(now)&&t.match.confidence!=dragon::Confidence::None&&plotted<5){
      uint32_t hash=2166136261u;for(uint8_t c:t.mac)hash=(hash^c)*16777619u;
      float angle=(hash%360)*.0174533f,r=8+std::clamp((-35.f-t.signal.smooth)/65.f,0.f,1.f)*30;
      int x=80+r*cosf(angle),y=73+r*sinf(angle);uint16_t col=color(dragon::familyColor(t.match.family));
      int labelX=x<80?2:116,labelY=34+int(plotted)*15;f.drawLine(x,y,labelX+(x<80?37:0),labelY+4,col);f.fillCircle(x,y,3,col);if(uint32_t(now-t.last)<1000)f.drawCircle(x,y,4+(now/180)%3,col);
      text(labelX,labelY,String(dragon::familyName(t.match.family)).substring(0,7),col);++plotted;
    }
    text(3,31,radioRunning?(radioBle?"BLE RX":"WIFI RX"):"PAUSED",TFT_GREEN);text(112,106,String(recon.count(now,true))+" clues",TFT_YELLOW);footer("A:List D:Pause C:Home");
  }else if(screen==Screen::Targets||screen==Screen::Hunt){
    header(screen==Screen::Hunt?"FOX HUNT / SIGNAL":scanDefinitions[targetFilter].name);auto& t=recon.targets[targetIndex];
    if(!targetVisible(t))text(5,40,"No matching observations");else{
      text(5,33,String(dragon::familyName(t.match.family)).substring(0,25),color(dragon::familyColor(t.match.family)));
      text(5,45,String(*t.name?t.name:"(unnamed)").substring(0,25));
      text(5,57,String(t.signal.value())+"dBm "+(t.fresh(now)?"LIVE":"STALE")+" CH"+String(t.channel),theme().accent);
      if(screen==Screen::Hunt){
        int previous=-1;for(unsigned i=0;i<48;++i){int v=t.history.recent(i,now);if(v==dragon::SignalHistory::Gap){previous=-1;continue;}int y=94-std::clamp(v+100,0,70)*26/70;if(previous>=0)f.drawLine(6+(i-1)*3,previous,6+i*3,y,theme().sweep);previous=y;}
        text(5,99,String(t.peak)+" peak / "+t.signal.direction(),theme().muted);
      }else{text(5,70,macText(t.mac),theme().muted);text(5,82,String(*vendorName?vendorName:addressKind(t.mac,t.ble,t.addressType)).substring(0,25),theme().muted);text(5,95,String(confidence(t.match.confidence))+" / "+t.packets+" frames",theme().muted);}
    }footer(screen==Screen::Hunt?"Signal only  B:Back":(targetShortcut==SecurityAction::Hunt?"Up/Dn A:Hunt D:More":"Up/Dn A:Select D:More"));
  }else if(screen==Screen::Files){header("SD FILE BROWSER");text(5,34,mp24::cardReady?currentPath.substring(0,19)+" p"+String(filePage+1):"SD unavailable");int first=(fileIndex/6)*6;for(int row=0;row<6&&first+row<fileCount;++row){int i=first+row;if(i==fileIndex)f.fillRect(1,47+row*11,158,11,theme().selection);text(4,48+row*11,String(fileDirs[i]?"+ ":"  ")+fileNames[i].substring(0,23));}footer(fileLoading?"Reading directory...":"A:Open #:Tools L/R:Page");}
  else if(screen==Screen::FileView){header("FILE PREVIEW");wrap(5,35,filePreview);footer(String("L/R:Page ")+String(previewOffset/168+1)+" B:Back");}
  else if(screen==Screen::CellularPassword){header("HOTSPOT PASSWORD");text(5,39,"Network",theme().muted);text(5,52,"HackerPhone-4G");text(5,72,"WPA2 password",theme().muted);text(5,85,cellularPassword,theme().accent);footer("A/B:Back  C:Home");}
  else if(screen==Screen::Cellular){header("CELLULAR / HOTSPOT");auto c=cellularStatus();String items[]={String(c.connected?"Data: connected":c.starting?"Data: connecting":"Start cellular data"),String(cellularShare?"Hotspot: on":"Start 4G hotspot"),"Stop data / hotspot","Test internet","Show WiFi password","Apply Mint APN","Enable automatic LTE","Enable VoLTE (restart)","Set PCM voice clock","Restart modem"};menuRows(items,10);footer(String(c.message).substring(0,26));}
  else if(screen==Screen::Tones){header("RINGTONES / RTTTL");String items[]={String("Call tone: ")+((toneEnabled&1)?"on":"off"),String("Text tone: ")+((toneEnabled&2)?"on":"off"),String("Recon alert: ")+((toneEnabled&4)?"on":"off"),String("Tool saved: ")+((toneEnabled&8)?"on":"off"),String("Alert volume: ")+toneVolume+"%","Load call.rtttl from SD","Load sms.rtttl from SD","Load recon.rtttl from SD","Load tool.rtttl from SD","Reset retro tones","Stop preview"};menuRows(items,11);footer("A:Preview L/R:Toggle/vol");}
  else if(screen==Screen::FileActions){header("SD FILE ACTIONS");String items[]={"Rename selected item","Copy selected file","Move file to trash","Create folder here","Back up original SPIFFS","Upload CSV to WiGLE","Upload CSV to WDG Wars","Use JPEG as wallpaper"};menuRows(items,8);footer(fileBusy()?"D:Cancel file operation":"A:Choose B:Back");}
  else if(screen==Screen::UploadReview){header("REVIEW EXTERNAL UPLOAD");text(5,36,uploadChoice==0?"Destination: WiGLE":"Destination: WDG Wars",theme().accent);wrap(5,50,fileNames[fileIndex],24,2);text(5,76,"Sends selected scan data",TFT_ORANGE);auto u=uploadStatus();text(5,88,String(u.message).substring(0,25));text(5,102,String(u.sent)+" / "+u.total+" bytes",theme().muted);footer("A:Send B:Back D:Cancel");}
  else if(screen==Screen::TrashConfirm){header("MOVE TO TRASH?");wrap(5,38,fileNames[fileIndex],24,3);text(5,78,"Recoverable in SD trash",theme().muted);footer("A:Move B:Cancel");}
  else if(screen==Screen::Playlist){header("SSID LIST EDITOR");String items[]={"Add SSID",String("Remove: ")+ssidName(playlistIndex),"Generate 10 random SSIDs","Save as beacon playlist","Load selected text file","Add observed SSIDs","Clear editor"};menuRows(items,7);footer("A:Choose L/R:SSID B:Back");}
  else if(screen==Screen::Mission){header(mission.active?"MISSION RECORDING":"RECON MISSIONS");String items[]={"Start WiFi + BLE mission","Start WiFi mission","Start BLE mission","Stop / save mission","Browse saved missions","Export Marauder AP JSON"};menuRows(items,6);footer(mission.active?"A:Choose / stop to finalize":"A:Choose B:Back");}
  else if(screen==Screen::MacSettings){header("RADIO MAC SETTINGS");String items[]={"Randomize AP MAC","Randomize station MAC","Restore factory AP MAC","Restore factory STA MAC","AP MAC = viewed target","STA MAC = viewed target"};menuRows(items,6);footer("Stop radios before change");}
  else if(screen==Screen::Music){header("MUSIC PLAYER");auto m=musicStatus();String name=m.path;int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);text(5,35,name.length()?name.substring(0,25):"SD /hackerphone/music",theme().accent);
    text(5,49,m.paused?"PAUSED":m.busy?"PLAYING":"STOPPED");text(5,61,String(m.elapsedMs/60000)+":"+(m.elapsedMs/1000%60<10?"0":"")+String(m.elapsedMs/1000%60)+"  Vol "+m.volume+"%");
    f.drawRect(5,75,150,5,theme().muted);if(m.size)f.fillRect(6,76,uint64_t(m.position)*148/m.size,3,theme().accent);
    text(5,87,String(m.message).substring(0,25),m.errors?TFT_ORANGE:theme().muted);text(5,101,m.repeat?"#:Repeat on  Up:Browse":"#:Repeat off Up:Browse",theme().muted);footer(m.busy?"A:Pause D:Stop L/R:Skip":"A:Play D:Stop L/R:Skip");}
  else if(screen==Screen::Leds){header("LEDS / NOTIFICATIONS");static const char* patterns[]={"Off","Solid","Breathe","Chase"};String items[16]={String("Pattern: ")+patterns[unsigned(ledSettings.pattern)],String("Brightness: ")+ledSettings.brightness,"Test LEDs / 5 seconds",String("Calls: ")+((ledSettings.notifications&1)?"on":"off"),String("Messages: ")+((ledSettings.notifications&2)?"on":"off"),String("Recon alerts: ")+((ledSettings.notifications&4)?"on":"off"),String("Tool completion: ")+((ledSettings.notifications&8)?"on":"off"),"Toggle all LEDs"};for(unsigned i=0;i<8;++i)items[i+8]=String("LED ")+String(i+1)+((ledSettings.mask&(1u<<i))?": enabled":": disabled");menuRows(items,16);footer("A:Change L/R:Level B:Back");}
  else if(screen==Screen::Settings){header("SETTINGS");String items[]={String("Theme: ")+theme().name,String("Radio: ")+(radioRunning?"running":"paused"),String("Scan: ")+modeName(),String("Channel: ")+(channelLock?String(channelLock):"hop 1-11"),String("CSV log: ")+(logging?"on":"off"),"Retry modem session",String("BLE scan: ")+(bleActiveScan?"active requests":"passive listen"),"Music player","LEDs / notifications","Test audio output","Lock keypad","Ringtones / RTTTL","Cellular / 4G hotspot","Wallpaper"};menuRows(items,14);footer("A:Change  B:Back");}
  else if(screen==Screen::Security){header(securityTitle(securityPage));unsigned count=0;const auto* items=securityItems(securityPage,count);int first=menu/6*6;for(int row=0;row<6&&first+row<int(count);++row){int i=first+row;if(i==menu)f.fillRoundRect(2,33+row*13,156,12,2,theme().selection);text(5,35+row*13,items[i].label);}footer("A:Open B:Back C:Home");}
  else if(screen==Screen::SecurityInfo&&!unavailableTool.isEmpty()){header("NOT IMPLEMENTED");wrap(5,38,unavailableTool,24,2);wrap(5,64,"This upstream mode is not implemented in HackerPhone.",24,4);footer("B:Back C:Home");}
  else if(screen==Screen::SecurityInfo){header("CAPABILITIES");text(5,35,"Marauder v1.19.2 mapping",theme().accent);text(5,49,"2.4 GHz WiFi / BLE only");text(5,62,"No GPS fix / no BT Classic");text(5,75,"CSI: channel-change clues");text(5,88,"TX peer effects unverified");text(5,101,"See docs/MARAUDER-SCOPE",theme().muted);footer("B:Back C:Home");}
  else if(screen==Screen::Csi){header("CSI MOTION");text(5,34,String("CH ")+radioChannel+"  samples "+csiMotion.samples,theme().accent);text(5,48,csiMotion.samples?macText(csiMotion.source):"Waiting for WiFi CSI");bool fresh=csiMotion.fresh(now);text(5,62,!csiActive()?"Stopped":!fresh?"No recent samples":!csiMotion.calibrated?"Calibrating: keep still":csiMotion.score>=20?"Channel change detected":"Baseline / low change",theme().accent);text(5,77,String("Change ")+String(csiMotion.score,1)+"% / drops "+csiDropped());f.drawRect(5,91,150,8,theme().muted);f.fillRect(6,92,std::min(148,int(csiMotion.score*1.48f)),6,theme().accent);text(5,104,"Clue, not person detection",theme().muted);footer("L/R:CH A:Cal B:Stop");}
  else if(screen==Screen::Tools){header("SECURITY TOOLKIT");String items[]={"RSSI radar","WiFi access points","WiFi stations","Probe requests","BLE devices","Channel analyzer","Traffic alerts",String(storageStatus.recording?"Stop & save PCAP":"Record WiFi PCAP"),"Record EAPOL only","WiFi / BLE attacks",String("Scan: ")+modeName(),"Stop all radio tools","Dedicated scanners","Packet / BLE analyzer","Connected network tools","Saved device / SSID lists","Find My live sound sweep","Recon missions","SSID list editor","Radio MAC settings"};menuRows(items,20);footer("Up/Dn A:Open C:Home");}
  else if(screen==Screen::SavedLists){header("SD OBSERVATION LISTS");String items[]={"Save all observations","Save WiFi access points","Save BLE / trackers","Save SSIDs as playlist","Browse / load saved lists","Clear current observations"};menuRows(items,6);footer("A:Open B:Back");}
  else if(screen==Screen::Scanners){header("DEVICE / PROTOCOL SCANS");String items[unsigned(ScanProfile::Count)];for(unsigned i=0;i<unsigned(ScanProfile::Count);++i)items[i]=scanDefinitions[i].name;menuRows(items,unsigned(ScanProfile::Count));footer("A:Scan B:Back");}
  else if(screen==Screen::PacketMonitor&&handshakePage){header("EAPOL EXCHANGE MONITOR");auto& e=recon.eapol;
    text(4,36,String("M1 ")+e.messages[0]+" / M2 "+e.messages[1],theme().accent);text(4,51,String("M3 ")+e.messages[2]+" / M4 "+e.messages[3],theme().accent);
    text(4,68,String("Complete sequences ")+e.complete);text(4,83,String("PMKID frames ")+e.pmkids);text(4,101,"Observed, MIC not verified",theme().muted);footer("D:Graph B:Back");}
  else if(screen==Screen::PacketMonitor){header("PACKET / BLE ANALYZER");
    unsigned latest=(rateHead+47)%48;unsigned peak=1;for(unsigned i=0;i<48;++i)peak=std::max<unsigned>(peak,std::max(wifiRates[i],bleRates[i]));
    text(4,33,String("WiFi ")+wifiRates[latest]+"/s BLE "+bleRates[latest]+"/s",theme().accent);
    for(unsigned i=1;i<48;++i){unsigned a=(rateHead+i-1)%48,b=(rateHead+i)%48;
      f.drawLine(5+(i-1)*3,76-wifiRates[a]*27/peak,5+i*3,76-wifiRates[b]*27/peak,TFT_GREEN);
      f.drawLine(5+(i-1)*3,76-bleRates[a]*27/peak,5+i*3,76-bleRates[b]*27/peak,TFT_CYAN);}
    text(4,80,String("M ")+recon.managementFrames+" D "+recon.dataFrames+" C "+recon.controlFrames,theme().muted);
    text(4,92,String("EAPOL ")+recon.eapolFrames+" SAE "+recon.saeFrames,theme().muted);
    text(4,104,String(modeName())+" drop "+radioDrops,theme().accent);footer("D:EAPOL L/R:Radio B:Back");}
  else if(screen==Screen::Network){header("CONNECTED NETWORK TOOLS");String items[11+unsigned(NetworkProbe::Count)]={"SSID: "+networkSsid,"WiFi password (hidden)","Target: "+networkHost,"Join configured WiFi","Save WiFi profile","Load WiFi profile","Target the gateway","Start WiFi hotspot","Start captive portal","Status / scan results","Stop / disconnect"};for(unsigned i=0;i<unsigned(NetworkProbe::Count);++i)items[11+i]=networkProbeNames[i];menuRows(items,11+unsigned(NetworkProbe::Count));footer("A:Open B:Back C:Stop");}
  else if(screen==Screen::NetEdit){header(networkField==0?"EDIT WIFI SSID":networkField==1?"EDIT WIFI PASSWORD":networkField==2?"EDIT TARGET IPV4":networkField==3?"EDIT TARGET BSSID":networkField==4?"EDIT CLIENT MAC":networkField==5?"EDIT BEACON SSID":networkField==6?"ADD PLAYLIST SSID":networkField==7?"RENAME SELECTED FILE":"NEW SD FOLDER");
    String shown=networkEdit;if(networkField==1&&!networkShowPassword){shown="";for(unsigned i=0;i<networkEdit.length();++i)shown+='*';}wrap(4,34,shown,25,3);
    text(4,69,networkField==2?"Digits / * inserts dot":networkUpper?"Multi-tap ABC / *:case":"Multi-tap abc / *:case",theme().accent);
    text(4,83,"Up/Dn: last character",theme().muted);text(4,95,networkField==1?"#:space D:show password":"#:space / *:letter case",theme().muted);footer("A:Save B:Erase C:Cancel");}
  else if(screen==Screen::NetReview){header("REVIEW NETWORK TOOL");text(4,35,networkSelection==7?"WiFi hotspot":networkSelection==8?"Captive portal":networkProbeNames[networkSelection-11],theme().accent);
    wrap(4,50,networkSelection<11?networkSsid:(networkSelection==12||networkSelection==13||networkSelection>=16)?"Connected local subnet":networkHost,25,2);
    text(4,78,networkSelection<11?"Local AP, no Internet uplink":"Active requests to target");text(4,95,"D stops scan; C disconnects",theme().muted);footer("A:Start B:Cancel");}
  else if(screen==Screen::NetResults){header("NETWORK RESULTS");auto s=networkStatus();text(4,33,String(s.message).substring(0,25),theme().accent);text(4,45,String("IP ")+ipText(s.address),theme().muted);
    text(4,57,String("T ")+s.tested+" Found "+s.found+" Web "+s.visits);char line[64];if(s.rows){networkResult%=s.rows;if(networkRow(networkResult,line,sizeof(line)))wrap(4,72,line,25,3);text(4,105,String(networkResult+1)+"/"+s.rows+(s.truncated?" (first 64)":""),theme().muted);}footer("D:Stop #:Save B:Menu");}
  else if(screen==Screen::TrackerLiveConfirm){header("BEEP ALL");wrap(4,35,"15-second active sweep. Attempts a sound request on up to 8 nearby Find My / DULT trackers.",25,5);text(4,96,"Writes do not prove sound",theme().muted);footer("A:Start B:Cancel");}
  else if(screen==Screen::TrackerLiveRun){header("BEEP ALL");wrap(4,35,trackerLive.message,25,3);text(4,72,String("Attempted ")+trackerLive.attempted+" / 8");text(4,85,String("Sound writes ")+trackerLive.writes);text(4,100,trackerLive.active?"15s automatic stop":"Session ended",theme().muted);footer("A/B:Stop C:Home");}
  else if(screen==Screen::TrackerConfirm){header("TRACKER SOUND REQUEST");text(4,35,macText(recon.targets[targetIndex].mac),theme().accent);wrap(4,51,"Connect and request sound using AirTag, Find My or DULT service.",25,3);text(4,93,"Tracker may reject request",theme().muted);footer("A:Connect B:Cancel");}
  else if(screen==Screen::TargetTools){header("SELECTED DEVICE");String items[]={"Signal fox hunt","Connect / BLE GATT","Replay BLE advert","Detection evidence","Raw advertisement","Use as attack AP","Use as attack client","Tracker sound request","Join this WiFi network","Replay BLE payload + MAC","Portal from probe SSID","Record this AP: all","Record this AP: EAPOL"};menuRows(items,13);footer("A:Open B:Back");}
  else if(screen==Screen::TargetInfo){
    header(detailPage==0?"DETECTION EVIDENCE":detailPage==1?"RAW BLE ADVERTISEMENT":detailPage==2?"ACCESS POINT DETAILS":detailPage==3?"AP / CLIENT MAP":"REMOTE ID BROADCAST");auto& t=recon.targets[targetIndex];
    if(!detailPage){text(5,34,confidence(t.match.confidence),theme().accent);wrap(5,47,t.match.evidence,25,4);text(5,91,String("Age ")+(now-t.last)/1000+"s / peak "+t.peak+"dBm",theme().muted);text(5,103,t.ble?String("Payload changes ")+t.advertChanges:String(t.signal.quality()),theme().muted);}
    else if(detailPage==2){if(t.ble||!t.accessPoint)text(5,40,"Choose a WiFi access point");else{
      text(5,34,String("Security bits ")+t.security+" / WPS "+t.ap.wps);text(5,47,String("SAE ")+t.ap.sae+" PMF "+(t.ap.pmfRequired?"required":t.ap.pmfCapable?"capable":"absent"));
      text(5,60,String("Beacon ")+t.ap.interval+" TU / IEs "+t.ap.tags);text(5,73,String("SSID variants ")+t.ap.ssidCount+(t.ap.ssidCount==3?"+":""));
      text(5,86,String("Maker ")+(t.ap.manufacturer[0]?t.ap.manufacturer:"unadvertised"));text(5,99,"Values are self-reported",theme().muted);}}
    else if(detailPage==4){auto d=recon.drone(t);if(!d)wrap(5,40,"No decoded Remote ID for this transmitter.",25,3);else{
      text(5,34,d->hasId?String(d->id).substring(0,25):"ID not received",theme().accent);
      if(d->hasLocation){text(5,48,String(d->latitude,5)+", "+String(d->longitude,5));text(5,61,String("Geo alt ")+String(d->altitude,1)+"m / "+String((now-d->locationAt)/1000)+"s");}else text(5,48,"Position not received");
      if(d->hasOperator){text(5,75,"Operator "+String((now-d->operatorAt)/1000)+"s");text(5,88,String(d->operatorLatitude,5)+", "+String(d->operatorLongitude,5));}
      text(5,103,"Self-reported / unverified",theme().muted);}}
    else if(detailPage==3){if(t.ble)text(5,40,"WiFi association map only");else{const uint8_t* ap=t.station?t.bssid:t.mac;text(5,34,String("AP ")+macText(ap),theme().accent);unsigned row=0;
      for(auto& peer:recon.targets)if(peer.used&&!peer.ble&&peer.station&&!memcmp(peer.bssid,ap,6)){if(row<5)text(5,48+row*12,macText(peer.mac)+(peer.fresh(now)?" live":" old"));++row;}if(!row)text(5,50,"No client TX observed");}}
    else if(!t.ble)text(5,40,"WiFi: use PCAP recording");else{char b[32];snprintf(b,sizeof(b),"Company 0x%04X / %u bytes",t.company,t.advertSize);text(5,33,b,theme().accent);for(unsigned row=0;row<6;++row){String line;for(unsigned col=0;col<8&&row*8+col<t.advertSize;++col){char hex[4];snprintf(hex,sizeof(hex),"%02X ",t.advert[row*8+col]);line+=hex;}text(5,47+row*10,line);} }
    footer("Left/Right page B:Back");
  }
  else if(screen==Screen::Channels){
    header("CHANNEL OBSERVATIONS");float rates[12]{};float maximum=1;for(int i=1;i<=11;++i){rates[i]=recon.channelMillis[i]?1000.f*recon.channelFrames[i]/recon.channelMillis[i]:0;maximum=std::max(maximum,rates[i]);}
    for(int i=1;i<=11;++i){int h=std::clamp(int(rates[i]*42/maximum),1,42);f.fillRect(5+(i-1)*14,86-h,10,h,i==radioChannel?theme().accent:theme().grid);text(5+(i-1)*14,89,String(i));}
    text(5,33,String("RX/s peak ")+int(maximum),theme().muted);text(5,103,String("Channel: ")+(channelLock?String(channelLock):"auto hop"),theme().accent);footer("L/R:Channel  B:Back");
  }
  else if(screen==Screen::Alerts){
    header("TRAFFIC / ALERT HISTORY");text(5,33,String("Disconnects ")+recon.traffic.disconnectFrames+" / "+recon.traffic.disconnectAlerts,theme().accent);
    text(5,45,String("BLE bursts ")+recon.traffic.bleAlerts+" SSID "+recon.ssidAlerts,theme().accent);
    text(5,57,String("EAPOL ")+recon.eapolFrames+" probes "+recon.probes,theme().muted);
    if(recon.eventCount){unsigned n=std::min<uint32_t>(16,recon.eventCount);eventIndex%=n;auto& e=recon.events[(recon.eventCount-1-eventIndex)%16];wrap(5,72,e.text,25,3);text(5,104,String((now-e.at)/1000)+"s ago / "+(eventIndex+1)+" of "+n,theme().muted);}else text(5,78,"No burst alerts recorded");footer("Up/Down history B:Back");
  }
  else if(screen==Screen::Gatt){
    header("BLE GATT EXPLORER");auto g=gattStatus();text(5,33,String(g.message).substring(0,25),theme().accent);GattRow row;
    if(gattRow(gattIndex,row)){text(5,46,String(gattIndex+1)+"/"+g.rows+" handle "+String(row.handle,HEX));text(5,58,String(row.uuid).substring(0,25));text(5,70,String("R:")+bool(row.flags&1)+" W:"+bool(row.flags&2)+" N:"+bool(row.flags&4)+" I:"+bool(row.flags&8),theme().muted);}
    String hex;for(unsigned i=0;i<std::min<unsigned>(g.valueSize,16);++i){char b[4];snprintf(b,sizeof(b),"%02X ",g.value[i]);hex+=b;}wrap(5,83,hex,24,2);text(5,105,String("Notifications ")+g.notifications,theme().muted);footer("A:Read D:Sub #:Save B:Exit");
  }
  else if(screen==Screen::Attacks){header("WIFI / BLE ATTACKS");constexpr unsigned count=unsigned(AttackMode::Count);String items[count+3];for(unsigned i=0;i<count;++i)items[i]=attackDefinitions[i].name;items[count]="Target / list settings";items[count+1]="Named beacons / replay";items[count+2]="Stop transmission";menuRows(items,count+3);footer("A:Review B:Back C:Home");}
  else if(screen==Screen::AttackConfig){header("ATTACK TARGET SETTINGS");auto& t=attackOptions.target;String items[]={"AP "+macText(t.bssid),"Client "+macText(t.client),"SSID: "+String(t.ssid),"Channel: "+String(t.channel),"CSA destination: "+String(t.destinationChannel),"Clear selected client","Add target to list",String("Use list: ")+(attackOptions.useList?"yes / ":"no / ")+attackListCount(),"Clear target list","Add observed AP clients","Remove last target","Add marked APs / clients"};menuRows(items,12);footer("A:Edit B:Back");}
  else if(screen==Screen::AttackConfirm){
    header("REVIEW ATTACK");const auto& def=attackDefinitions[unsigned(pendingAttack)];auto& t=attackOptions.target;
    text(5,34,String(def.name).substring(0,25),theme().accent);
    bool list=attackOptions.useList&&!def.ble&&def.needsAp;
    text(5,47,list?String("Selected list: ")+attackListCount():def.ble?"Nearby BLE receivers":pendingAttack==AttackMode::SsidList?String(attackOptions.ssidPath).substring(13,38):String(t.ssid).substring(0,25));
    text(5,59,list?"250ms per target / # toggle":def.needsAp?macText(t.bssid):def.ble?"Pairing advertisement test":"Own radio / configured SSID",theme().muted);
    text(5,71,String(attackOptions.durationSeconds)+"s / "+attackOptions.packetsPerSecond+"pps / CH"+t.channel);
    text(5,83,t.hasClient?"Client "+macText(t.client):"Client: broadcast",theme().muted);
    char reason[64];bool ok=attackAvailable(pendingAttack,reason,sizeof(reason));text(5,98,String(reason).substring(0,25),ok?theme().accent:TFT_ORANGE);footer("A:Start D:Rate L/R:Time");
  }
  else if(screen==Screen::AttackRun){
    header("ATTACK SESSION");text(5,34,String(attackDefinitions[unsigned(attackStatus.mode)].name).substring(0,25),theme().accent);
    text(5,48,attackStatus.active?"TRANSMITTING":"STOPPED",attackStatus.active?TFT_ORANGE:theme().muted);
    text(5,61,String("Driver accepted ")+attackStatus.accepted);text(5,73,String("Errors ")+attackStatus.errors+" / EAPOL "+recon.eapolFrames);
    text(5,86,String(attackStatus.message).substring(0,25));text(5,101,"Effect needs verification",theme().muted);footer("A/B:Stop C:Home");
  }
  else if(screen==Screen::Lab){header("RADIO TEST TOOLS");String items[]={"WiFi beacon / 15s","BLE beacon / 15s","Stop transmission"};menuRows(items,3);text(5,78,lab.mode==LabMode::Off?"IDLE":"TRANSMITTING",lab.mode==LabMode::Off?theme().muted:TFT_ORANGE);text(5,90,String(lab.message).substring(0,25));text(5,103,String("Accepted ")+lab.accepted+" errors "+lab.errors,theme().muted);footer("A:Review B:Stop/back");}
  else if(screen==Screen::LabConfirm){header("REVIEW RADIO TEST");text(5,35,pendingLab==LabMode::WifiBeacon?"WiFi beacon transmission":pendingLab==LabMode::BleIdentityReplay?"BLE identity replay":pendingLab==LabMode::BleReplay?"BLE advert replay":"BLE beacon transmission",theme().accent);text(5,51,pendingLab==LabMode::BleIdentityReplay?macText(recon.targets[targetIndex].mac):pendingLab==LabMode::BleReplay?"Selected payload; own MAC":"Name: HackerPhone-Lab");text(5,65,"Duration: 15 seconds");text(5,79,pendingLab==LabMode::WifiBeacon?"10 frames/s, selected CH":"100ms advertising interval");text(5,96,"C or B stops the session",theme().muted);footer("A:Start B:Cancel");}
  else if(screen==Screen::Infrared){header("INFRARED");String items[]={"Record remote signal","Browse SD remotes","Current signal",String("Carrier: ")+String(irFrequency()/1000)+" kHz","Save current signal","Stop IR"};menuRows(items,6);footer("A:Open B:Back C:Home");}
  else if(screen==Screen::IrSignal){
    header("IR REMOTE");const auto* s=irSignal();
    if(irStatus.state==IrState::Learning){text(5,38,"RECORDING",theme().accent);text(5,54,"Point remote at IR module");text(5,67,"Press a button once");text(5,80,String(irFrequency()/1000)+" kHz assumed carrier");}
    else{ text(5,35,s?String(s->name).substring(0,25):"No signal selected",theme().accent);text(5,49,s?String(s->count)+" pulses / "+String(s->frequency/1000)+" kHz":"Record or browse SD");text(5,63,irStatus.library?"SD button #"+String(irStatus.record):irStatus.unsaved?"UNSAVED - D saves to SD":"Stored signal");text(5,77,irStatus.state==IrState::Sending?"TRANSMITTING":"A:Send once  D:Save",irStatus.state==IrState::Sending?TFT_ORANGE:theme().muted);}
    wrap(5,91,irStatus.message,25,2);footer(irBusy()?"A/B:Stop C:Home":"L/R:Button B:IR menu");
  }
  else if(screen==Screen::Incoming){header(phone.state().call==Call::Ringing?"INCOMING CALL":"PHONE CALL");int found=contacts.find(phone.state().caller);if(found>=0)text(5,35,contacts.at(found)->name,theme().accent);wrap(5,49,phone.state().caller,24,2);text(5,80,phone.state().call==Call::Active?"Connected":phone.state().call==Call::Idle?"Call ended":phone.state().call==Call::Answering?"Answering...":phone.state().call==Call::Ending?"Ending...":"Ringing",theme().accent);text(5,99,String(phone.state().error).substring(0,25),theme().muted);footer(phone.state().call==Call::Ringing?"A:Answer B:Decline":phone.state().call==Call::Idle?"B:Back":"B:End call");}
  else {header("ENGINEERING BUILD 0.8.2");text(5,35,String("Keys ")+(mp24::keysReady?"OK":"FAIL")+" / "+mp24::keyEvents);text(5,47,String("SD ")+(mp24::cardReady?"OK":"unavailable"));text(5,59,"Heap "+String(ESP.getFreeHeap()/1024)+"K");text(5,71,"PSRAM "+String(ESP.getFreePsram()/1024)+"K");text(5,83,"Modem "+String(phone.state().online?"OK":"starting/offline"));text(5,95,"WiFi "+String(recon.wifiFrames)+" BLE "+String(recon.bleFrames));footer("C:Home");}
  if(notice.length()&&uint32_t(now-noticeAt)<2500){f.fillRect(0,101,160,14,theme().selection);text(3,104,notice.substring(0,26),TFT_YELLOW);}
  if(volumeAt&&uint32_t(now-volumeAt)<1500){f.fillRoundRect(20,90,120,22,4,TFT_BLACK);text(35,97,String("Volume ")+musicStatus().volume+"%",theme().accent);}
  mp24::present();
}
static void serialCommands(uint32_t now){
  // Fits the 1024-byte RTTTL payload plus its command, or two full SD paths.
  static char line[1152];static unsigned n=0;static bool overflow=false;
  while(Serial.available()){char c=Serial.read();if(c=='\r')continue;if(c!='\n'){if(!overflow&&n+1<sizeof(line))line[n++]=c;else overflow=true;continue;}line[n]=0;n=0;if(overflow){overflow=false;Serial.println("HP_ERROR Command too long");continue;}
    if(shuttingDown){Serial.println("HP_SHUTTING_DOWN");continue;}
    if(!ready&&strcmp(line,"INFO")&&strcmp(line,"DISPLAY")){Serial.println("HP_NOT_READY Use INFO or DISPLAY");continue;}
    if(!strcmp(line,"CONTACTS")){openContacts();Serial.println("HP_CONTACTS_SCREEN");continue;}
    if(!strcmp(line,"CONTACTS STATUS")){Serial.printf("HP_CONTACTS ready=%u count=%u capacity=%u generation=%lu\n",contactsReady,contacts.count(),ContactBook::Capacity,(unsigned long)contactGeneration);continue;}
    if(!strcmp(line,"SIGNAL")){Serial.printf("HP_SIGNAL bars=%d dbm=%d age_ms=%lu\n",phone.state().signalBars(now),phone.state().signalDbm,(unsigned long)(now-phone.state().signalAt));continue;}
    if(!strncmp(line,"UI KEY ",7)){static const char* names[]={"0","1","2","3","4","5","6","7","8","9","STAR","HASH","UP","DOWN","LEFT","RIGHT","A","B","C","D","ENTER"};static const mp24::Key keys[]={mp24::K0,mp24::K1,mp24::K2,mp24::K3,mp24::K4,mp24::K5,mp24::K6,mp24::K7,mp24::K8,mp24::K9,mp24::Star,mp24::Hash,mp24::Up,mp24::Down,mp24::Left,mp24::Right,mp24::A,mp24::B,mp24::C,mp24::D,mp24::Enter};bool found=false;for(unsigned i=0;i<21;++i)if(!strcmp(line+7,names[i])){key(keys[i],now);found=true;break;}Serial.println(found?"HP_UI_KEY OK":"HP_ERROR UI key");continue;}
    if(!strcmp(line,"UI STATE")){Serial.printf("HP_UI screen=%u menu=%d page=%u\n",unsigned(screen),menu,unsigned(securityPage));continue;}
    if(!strcmp(line,"CSI STATUS")){Serial.printf("HP_CSI active=%u samples=%lu calibrated=%u fresh=%u score=%.2f drops=%lu channel=%u\n",csiActive(),(unsigned long)csiMotion.samples,csiMotion.calibrated,csiMotion.fresh(now),csiMotion.score,(unsigned long)csiDropped(),radioChannel);continue;}
    if(!strcmp(line,"CSI STOP")){csiStop();radioStop();Serial.println("HP_CSI STOPPED");continue;}
    if(!strcmp(line,"BATTERY")){auto b=mp24::batteryStatus(now);Serial.printf("HP_BATTERY ready=%u source=%u mv=%u percent=%d low=%u\n",mp24::batteryReady(),unsigned(b.power),b.millivolts,b.power==BatteryPower::Battery?int(b.percent):-1,b.low);continue;}
    if(!strcmp(line,"BATTERY HISTORY")){for(int age=31;age>=0;--age){mp24::BatterySample b;if(mp24::batteryHistory(age,b))Serial.printf("HP_BATTERY_SAMPLE at=%lu mv=%u inputs=%u valid=%u host=%u charging=%u\n",(unsigned long)b.at,b.railMv,b.inputs,b.valid,b.host,b.charging);}Serial.println("HP_BATTERY_HISTORY_END");continue;}
    if(!strcmp(line,"PHONE STATUS")){const auto& p=phone.state();Serial.printf("HP_PHONE online=%u sim=%u eps=%u cs=%u ps=%u signal=%d known=%u call=%u busy=%u timeouts=%lu malformed=%lu error=%s\n",p.online,unsigned(p.sim),p.registration,p.circuitRegistration,p.packetRegistration,p.signalDbm,p.signalKnown,unsigned(p.call),phone.busy(),(unsigned long)p.timeouts,(unsigned long)p.malformedLines,p.error);continue;}
    if(!strncmp(line,"PHONE QUERY ",12)){Serial.printf("HP_PHONE_QUERY result=%u\n",unsigned(phone.inspect(line+12,now)));continue;}
    if(!strncmp(line,"PHONE DIAL ",11)){Serial.printf("HP_PHONE_DIAL result=%u\n",unsigned(phone.dial(line+11,now)));continue;}
    if(!strcmp(line,"PHONE ANSWER")){Serial.printf("HP_PHONE_ANSWER result=%u\n",unsigned(phone.answer(now)));continue;}
    if(!strcmp(line,"PHONE HANGUP")){Serial.printf("HP_PHONE_HANGUP result=%u\n",unsigned(phone.hangup(now)));continue;}
    if(!strcmp(line,"VOICE STATUS")){auto v=voiceStatus();Serial.printf("HP_VOICE active=%u busy=%u frames=%lu errors=%lu down_peak=%u mic_left=%u mic_right=%u other_peak=%u error=%d stage=%u\n",v.active,v.busy,(unsigned long)v.frames,(unsigned long)v.errors,v.downPeak,v.micLeft,v.micRight,v.otherPeak,v.error,v.stage);continue;}
    if(!strcmp(line,"VOICE TEST")){Serial.printf("HP_VOICE_TEST %s\n",voiceTest(phone.state(),now)?"STARTED":"BUSY");continue;}
    if(!strncmp(line,"PHONE CONFIG ",13)){Serial.printf("HP_PHONE_CONFIG result=%u\n",unsigned(cellularOwnsModem()?Request::Busy:phone.configure(line+13,now)));continue;}
    if(!strcmp(line,"CELL START")){Serial.printf("HP_CELL %s\n",cellularStart(phone)?"STARTING":"BUSY/UNREGISTERED");continue;}
    if(!strcmp(line,"CELL STOP")){cellularStop();Serial.println("HP_CELL STOPPING");continue;}
    if(!strcmp(line,"CELL HOTSPOT ON")){Serial.printf("HP_CELL_HOTSPOT %s\n",startCellHotspot()?"STARTING":"UNAVAILABLE");continue;}
    if(!strcmp(line,"CELL HOTSPOT OFF")){cellularShare=false;networkStop();Serial.println("HP_CELL_HOTSPOT OFF");continue;}
    if(!strcmp(line,"CELL WIFI")){Serial.printf("HP_CELL_WIFI ssid=HackerPhone-4G password=%s\n",cellularPassword.c_str());continue;}
    if(!strcmp(line,"CELLULAR")){screen=Screen::Cellular;menu=0;Serial.println("HP_CELL_SCREEN");continue;}
    if(!strcmp(line,"CELL TEST")){Serial.printf("HP_CELL_TEST %s\n",cellularTest()?"STARTED":"UNAVAILABLE");continue;}
    if(!strcmp(line,"CELL STATUS")){auto s=cellularStatus();Serial.printf("HP_CELL active=%u starting=%u connected=%u stopping=%u ip=%s dns=%s baud=%lu message=%s\n",s.active,s.starting,s.connected,s.stopping,ipText(s.address).c_str(),ipText(s.dns).c_str(),(unsigned long)s.baud,s.message);continue;}
    if(!strcmp(line,"PHONE REPLY")){const auto& d=phone.diagnostic();Serial.printf("HP_PHONE_REPLY outcome=%u truncated=%u command=%s\n",unsigned(d.outcome),d.truncated,d.command);Serial.print(d.reply);Serial.println("HP_PHONE_REPLY_END");continue;}
    if(!strcmp(line,"SD INFO")){Serial.printf("HP_SD ready=%u type=%u card_bytes=%llu\n",mp24::cardReady,mp24::cardReady?SD.cardType():0,mp24::cardReady?(unsigned long long)SD.cardSize():0ull);continue;}
    if(!strncmp(line,"SD LIST ",8)){const char* path=line+8;if(!mp24::cardReady||!(safeSdPath(path)||!strcmp(path,"/"))){Serial.println("HP_ERROR SD path");continue;}File dir=SD.open(path);if(!dir||!dir.isDirectory()){Serial.println("HP_ERROR SD directory");continue;}unsigned count=0;while(count<32){File entry=dir.openNextFile();if(!entry)break;Serial.printf("HP_SD_ENTRY dir=%u bytes=%lu name=%s\n",entry.isDirectory(),(unsigned long)entry.size(),entry.name());entry.close();++count;}dir.close();Serial.println("HP_SD_LIST_END");continue;}
    if(!strcmp(line,"INFO"))Serial.printf("HP_INFO v0.9.0-dev MP24 160x128 keys=%d events=%lu i2cerr=%lu sd=%d modem=%d sim=%u heap=%u psram=%u wifi=%lu ble=%lu drops=%lu\n",mp24::keysReady,(unsigned long)mp24::keyEvents,(unsigned long)mp24::i2cErrors,mp24::cardReady,phone.state().online,unsigned(phone.state().sim),ESP.getFreeHeap(),ESP.getFreePsram(),(unsigned long)recon.wifiFrames,(unsigned long)recon.bleFrames,(unsigned long)radioDrops);
    else if(!strcmp(line,"DISPLAY"))Serial.printf("HP_DISPLAY frames=%lu errors=%lu light=%d\n",(unsigned long)mp24::displayFrames,(unsigned long)mp24::displayErrors,mp24::lightReady);
    else if(!strcmp(line,"LIGHT")){mp24::backlight(true);Serial.printf("HP_LIGHT ready=%u\n",mp24::lightReady);}
    else if(!strcmp(line,"HEALTH"))Serial.printf("HP_HEALTH uptime=%lu stack_free=%u heap_ok=%d logging=%d log_bytes=%lu targets=%u\n",(unsigned long)now,unsigned(uxTaskGetStackHighWaterMark(nullptr)),heap_caps_check_integrity_all(false),logging,(unsigned long)(session?session.size():0),unsigned(recon.count(now)));
    else if(!strncmp(line,"FILE RENAME ",12)&&logging){Serial.println("HP_FILE FAILED Stop CSV logging first");}
    else if(!strncmp(line,"FILE TRASH ",11)&&logging){Serial.println("HP_FILE FAILED Stop CSV logging first");}
    else if(fileCommand(line)){}
    else if(toneCommand(line)){}
    else if(!strncmp(line,"UPLOAD WIGLE ",13))Serial.printf("HP_UPLOAD %s\n",uploadStart(0,line+13)?"STARTED":"FAILED");
    else if(!strncmp(line,"UPLOAD WDG ",11))Serial.printf("HP_UPLOAD %s\n",uploadStart(1,line+11)?"STARTED":"FAILED");
    else if(!strcmp(line,"UPLOAD CANCEL")){uploadCancel();Serial.println("HP_UPLOAD CANCELLED");}
    else if(!strcmp(line,"UPLOAD STATUS")){auto u=uploadStatus();Serial.printf("HP_UPLOAD busy=%u sent=%lu total=%lu http=%d accepted=%u message=%s\n",u.busy,(unsigned long)u.sent,(unsigned long)u.total,u.http,u.accepted,u.message);}

    else if(!strcmp(line,"TONES")){screen=Screen::Tones;menu=0;}
    else if(editorCommand(line)){}
    else if(!strcmp(line,"MUSIC")){screen=Screen::Music;}
    else if(!strcmp(line,"MUSIC STATUS")){auto m=musicStatus();Serial.printf("HP_MUSIC busy=%u paused=%u volume=%u rate=%lu channels=%u frames=%lu elapsed=%lu errors=%lu stack=%lu path=%s message=%s\n",m.busy,m.paused,m.volume,(unsigned long)m.rate,m.channels,(unsigned long)m.frames,(unsigned long)m.elapsedMs,(unsigned long)m.errors,(unsigned long)m.stackFree,m.path,m.message);}
    else if(!strncmp(line,"MUSIC PLAY ",11))Serial.printf("HP_MUSIC %s\n",!phone.state().phonePriority()&&musicPlay(line+11)?"QUEUED":"FAILED");
    else if(!strcmp(line,"MUSIC TEST"))Serial.printf("HP_MUSIC %s\n",!phone.state().phonePriority()&&musicTone()?"QUEUED":"FAILED");
    else if(!strcmp(line,"MUSIC STOP")){musicStop();nextMusic=0;Serial.println("HP_MUSIC STOPPING");}
    else if(!strcmp(line,"MUSIC PAUSE")){musicPause();Serial.println("HP_MUSIC TOGGLED");}
    else if(!strncmp(line,"VOLUME ",7)){unsigned value;char extra;if(sscanf(line+7,"%u%c",&value,&extra)==1&&value<=100){musicVolume(value);volumeAt=volumeSaveAt=now;Serial.println("HP_VOLUME OK");}else Serial.println("HP_VOLUME INVALID");}
    else if(!strcmp(line,"MISSION")){screen=Screen::Mission;menu=0;}
    else if(!strncmp(line,"MISSION START ",14)){unsigned mode;char extra;bool ok=sscanf(line+14,"%u%c",&mode,&extra)==1&&mode<=2&&!phone.state().phonePriority();if(ok){stopTools();if(logging){session.flush();session.close();logging=false;}ok=missionStart(mode);}Serial.printf("HP_MISSION %s path=%s\n",ok?"STARTED":"FAILED",mission.path);}
    else if(!strcmp(line,"MISSION STOP")){missionStop();Serial.println("HP_MISSION STOPPED");}
    else if(!strcmp(line,"MISSION STATUS"))Serial.printf("HP_MISSION active=%u records=%lu observations=%lu links=%lu probes=%lu alerts=%lu bytes=%lu error=%u path=%s\n",mission.active,(unsigned long)mission.records,(unsigned long)mission.observed,(unsigned long)mission.relationships,(unsigned long)mission.probes,(unsigned long)mission.alerts,(unsigned long)mission.bytes,mission.error,mission.path);
    else if(!strcmp(line,"PLAYLIST")){screen=Screen::Playlist;menu=0;}
    else if(!strcmp(line,"MACS")){screen=Screen::MacSettings;menu=0;}
    else if(!strcmp(line,"LEDS")){screen=Screen::Leds;menu=0;}
    else if(!strcmp(line,"LEDS TEST")){ledsTest(now);Serial.printf("HP_LEDS ready=%u\n",ledSettings.ready);}
    else if(!strcmp(line,"CONTROLS"))Serial.printf("HP_CONTROLS power=%u held=%lu locked=%u shutdown=%u leds=%u volume=%u keys=%lu\n",mp24::powerPressed(),(unsigned long)powerButton.held(now),locked,shuttingDown,ledSettings.ready,musicStatus().volume,(unsigned long)mp24::keyEvents);
    else if(!strcmp(line,"LOCK")){locked=true;mp24::backlight(false);Serial.println("HP_LOCKED");}
    else if(!strcmp(line,"UNLOCK")){locked=false;mp24::backlight(true);Serial.println("HP_UNLOCKED");}
    else if(!strcmp(line,"HOME")){irStop();trackerLiveStop();attackStop();labStop();networkStop();gattStop();screen=Screen::Home;menu=0;recon.selected=recon.pinned=-1;}
    else if(!strcmp(line,"BLE ACTIVE 0")||!strcmp(line,"BLE ACTIVE 1")){auto net=networkStatus();bool ok=!attackStatus.active&&lab.mode==LabMode::Off&&!trackerLive.active&&!gattStatus().busy&&!gattStatus().connected&&!net.busy&&!net.connected&&!net.hotspot;if(ok)radioSetBleActive(line[11]=='1');Serial.printf("HP_BLE_SCAN %s active=%u\n",ok?"OK":"BUSY",bleActiveScan);}
    else if(!strcmp(line,"RADIO STATUS")){uint8_t channel=0;wifi_second_chan_t secondary;esp_err_t error=esp_wifi_get_channel(&channel,&secondary);Serial.printf("HP_RADIO running=%u mode=%u logical=%u actual=%u error=%d\n",radioRunning,unsigned(radioMode),radioChannel,channel,error);}
    else if(!strncmp(line,"CHANNEL ",8)){char* end;unsigned long ch=strtoul(line+8,&end,10);auto net=networkStatus();bool ok=end!=line+8&&!*end&&ch<=11&&!attackStatus.active&&!net.connected&&!net.connecting&&!net.hotspot;
      if(ok){recon.selected=-1;channelLock=ch;}Serial.printf("HP_CHANNEL %s\n",ok?"OK":"FAILED");}
    else if(!strncmp(line,"APINFO ",7)){char* end;unsigned long i=strtoul(line+7,&end,10);if(end==line+7||*end||i>=ReconCore::Capacity||!recon.targets[i].accessPoint)Serial.println("HP_ERROR AP index");else{auto& t=recon.targets[i];Serial.printf("HP_APINFO channel=%u security=%u wps=%u sae=%u pmf_capable=%u pmf_required=%u variants=%u beacon_bytes=%u\n",t.channel,t.security,t.ap.wps,t.ap.sae,t.ap.pmfCapable,t.ap.pmfRequired,t.ap.ssidCount,unsigned(radioBeacon(t.mac,nullptr,0)));}}
    else if(!strcmp(line,"IR")){openInfrared();Serial.println("HP_IR MENU");}
    else if(!strcmp(line,"IR STATUS")){auto s=irSignal();Serial.printf("HP_IR state=%u count=%u hz=%lu unsaved=%u library=%u record=%u learned=%lu sent=%lu message=%s\n",unsigned(irStatus.state),s?s->count:0,(unsigned long)(s?s->frequency:irFrequency()),irStatus.unsaved,irStatus.library,irStatus.record,(unsigned long)irStatus.learned,(unsigned long)irStatus.sent,irStatus.message);}
    else if(!strcmp(line,"IR STOP")){irStop();Serial.println("HP_IR STOPPED");}
    else if(!strcmp(line,"IR SELFTEST")){Serial.printf("HP_IR_SELFTEST %s\n",irStorageTest()?"PASS":"FAIL");}
    else if(!strcmp(line,"IR RECORD")){openInfrared();bool ok=!phone.state().phonePriority()&&irLearn();if(ok)screen=Screen::IrSignal;Serial.printf("HP_IR %s %s\n",ok?"RECORDING":"FAILED",irStatus.message);}
    else if(!strcmp(line,"IR SEND")){bool ok=!phone.state().phonePriority()&&irSend();if(ok)screen=Screen::IrSignal;Serial.printf("HP_IR %s %s\n",ok?"SENDING":"FAILED",irStatus.message);}
    else if(!strcmp(line,"IR SAVE")||!strncmp(line,"IR SAVE ",8)){bool ok=irSave(strlen(line)>8?line+8:nullptr);Serial.printf("HP_IR %s %s\n",ok?"SAVED":"FAILED",irStatus.message);}
    else if(!strncmp(line,"IR OPEN ",8)){openInfrared();bool ok=irOpen(line+8);screen=Screen::IrSignal;Serial.printf("HP_IR %s %s\n",ok?"LOADED":"FAILED",irStatus.message);}
    else if(!strcmp(line,"IR NEXT")||!strcmp(line,"IR PREV")){bool ok=!strcmp(line,"IR NEXT")?irNext():irPrevious();Serial.printf("HP_IR %s %s\n",ok?"LOADED":"FAILED",irStatus.message);}
    else if(!strncmp(line,"IR FREQ ",8)){char* end;unsigned long hz=strtoul(line+8,&end,10);bool ok=end!=line+8&&!*end&&irSetFrequency(hz);Serial.printf("HP_IR %s\n",ok?"CONFIGURED":"FAILED");}
    else if(!strcmp(line,"TOOLS")){securityActive=true;securityPage=SecurityPage::Root;screen=Screen::Security;menu=0;Serial.println("HP_SECURITY");}
    else if(!strcmp(line,"SCANNERS")){screen=Screen::Scanners;menu=0;}
    else if(!strcmp(line,"SCANS LIST")){for(unsigned i=0;i<unsigned(ScanProfile::Count);++i)Serial.printf("HP_SCAN %u %s\n",i,scanDefinitions[i].name);Serial.println("HP_SCANS_END");}
    else if(!strncmp(line,"SCAN ",5)){char* end;unsigned long i=strtoul(line+5,&end,10);if(end!=line+5&&!*end&&i<unsigned(ScanProfile::Count)&&!phone.state().phonePriority()){chooseScanner(i);Serial.println("HP_SCAN_SELECTED");}else Serial.println("HP_ERROR scan index");}
    else if(!strcmp(line,"PACKETS")){if(startListening())screen=Screen::PacketMonitor;Serial.printf("HP_PACKETS mgmt=%lu data=%lu control=%lu beacon=%lu sae=%lu eapol=%lu\n",(unsigned long)recon.managementFrames,(unsigned long)recon.dataFrames,(unsigned long)recon.controlFrames,(unsigned long)recon.beacons,(unsigned long)recon.saeFrames,(unsigned long)recon.eapolFrames);}
    else if(!strcmp(line,"EAPOL STATUS")){auto& e=recon.eapol;Serial.printf("HP_EAPOL m1=%lu m2=%lu m3=%lu m4=%lu complete=%lu pmkid_frames=%lu\n",(unsigned long)e.messages[0],(unsigned long)e.messages[1],(unsigned long)e.messages[2],(unsigned long)e.messages[3],(unsigned long)e.complete,(unsigned long)e.pmkids);}
    else if(!strcmp(line,"LISTS")){screen=Screen::SavedLists;menu=0;Serial.println("HP_LISTS_MENU");}
    else if(!strcmp(line,"LIST SAVE ALL")||!strcmp(line,"LIST SAVE AP")||!strcmp(line,"LIST SAVE BLE")){bool ok=saveReconList(!strcmp(line,"LIST SAVE ALL")?0:!strcmp(line,"LIST SAVE AP")?1:4);Serial.printf("HP_LIST_SAVE %s %s\n",ok?"OK":"FAILED",ok?savedListPath:"");}
    else if(!strcmp(line,"LIST SAVE SSID")){bool ok=saveSsidList();if(ok)snprintf(attackOptions.ssidPath,sizeof(attackOptions.ssidPath),"%s",savedListPath);Serial.printf("HP_LIST_SAVE %s %s\n",ok?"OK":"FAILED",ok?savedListPath:"");}
    else if(!strncmp(line,"LIST LOAD ",10)){stopTools();bool ok=loadReconList(line+10);Serial.printf("HP_LIST_LOAD %s %s\n",ok?"OK":"FAILED",savedListMessage);}
    else if(!strncmp(line,"SSID FILE ",10)){const char* path=line+10;bool ok=!attackStatus.active&&strlen(path)<sizeof(attackOptions.ssidPath)&&!strncmp(path,"/hackerphone/",13)&&safeRelativePath(path+13);if(ok)snprintf(attackOptions.ssidPath,sizeof(attackOptions.ssidPath),"%s",path);Serial.printf("HP_SSID_FILE %s\n",ok?"OK":"FAILED");}
    else if(!strcmp(line,"NETWORK")){stopTools();screen=Screen::Network;menu=0;Serial.println("HP_NETWORK_MENU");}
    else if(!strcmp(line,"NETWORK PORTALTEST")){Serial.printf("HP_NETWORK_PORTALTEST %s\n",networkPortalTest()?"STARTED":"FAILED");}
    else if(!strcmp(line,"NETWORK SELFTEST")){bool ok=!phone.state().phonePriority()&&networkSelfTest();Serial.printf("HP_NETWORK_SELFTEST %s\n",ok?"STARTED":"FAILED");}
    else if(!strcmp(line,"NETWORK STATUS")){auto s=networkStatus();Serial.printf("HP_NETWORK connected=%u connecting=%u ap=%u portal=%u busy=%u ip=%s interface_up=%u tested=%lu found=%lu rows=%u visits=%lu forms=%lu saved=%lu lost=%lu message=%s\n",s.connected,s.connecting,s.hotspot,s.portal,s.busy,ipText(s.address).c_str(),s.interfaceUp,(unsigned long)s.tested,(unsigned long)s.found,s.rows,(unsigned long)s.visits,(unsigned long)s.forms,(unsigned long)s.formsSaved,(unsigned long)s.formsLost,s.message);}
    else if(!strcmp(line,"NETWORK STOP")){networkStop();Serial.println("HP_NETWORK_STOPPED");}
    else if(!strcmp(line,"NETWORK CANCEL")){networkCancelProbe();Serial.println("HP_NETWORK_CANCELLED");}
    else if(!strcmp(line,"NETWORK SAVE"))Serial.printf("HP_NETWORK_SAVE %s\n",networkSaveResults()?"OK":"FAILED");
    else if(!strcmp(line,"NETWORK RESULTS")){char row[64];for(unsigned i=0;networkRow(i,row,sizeof(row));++i)Serial.printf("HP_NET_ROW %u %s\n",i,row);Serial.println("HP_NET_END");}
    else if(!strncmp(line,"NETWORK SSID ",13)||!strncmp(line,"NETWORK PASSWORD ",17)||!strncmp(line,"NETWORK HOST ",13)){
      bool pass=!strncmp(line,"NETWORK PASSWORD ",17),host=!strncmp(line,"NETWORK HOST ",13);const char* value=line+(pass?17:13);size_t size=strlen(value);uint32_t ip;
      bool ok=pass?size<=63:host?parseIpv4(value,ip):size>0&&size<=32;if(ok){if(pass)networkPassword=value;else if(host)networkHost=value;else networkSsid=value;}Serial.printf("HP_NETWORK_CONFIG %s\n",ok?"OK":"FAILED");}
    else if(!strcmp(line,"NETWORK JOIN")||!strcmp(line,"NETWORK AP")||!strcmp(line,"NETWORK PORTAL")){
      trackerLiveStop();attackStop();labStop();gattStop();radioStop();captureStop();bool ok=!phone.state().phonePriority()&&!gattStatus().busy&&!gattStatus().connected;
      if(ok)ok=!strcmp(line,"NETWORK JOIN")?networkJoin(networkSsid.c_str(),networkPassword.c_str()):networkHotspot(networkSsid.c_str(),networkPassword.c_str(),!strcmp(line,"NETWORK PORTAL"));
      if(ok){screen=Screen::NetResults;networkResult=0;}Serial.printf("HP_NETWORK_START %s\n",ok?"OK":"FAILED");}
    else if(!strncmp(line,"NETWORK PROBE ",14)){char* end;unsigned long mode=strtoul(line+14,&end,10);bool ok=end!=line+14&&!*end&&mode<unsigned(NetworkProbe::Count)&&!phone.state().phonePriority()&&networkProbe(NetworkProbe(mode),networkHost.c_str());if(ok){screen=Screen::NetResults;networkResult=0;}Serial.printf("HP_NETWORK_PROBE %s\n",ok?"STARTED":"FAILED");}
    else if(!strcmp(line,"TRACKER LIVE STOP")){trackerLiveStop();Serial.println("HP_TRACKER_LIVE STOPPED");}
    else if(!strcmp(line,"TRACKER LIVE STATUS")){Serial.printf("HP_TRACKER_LIVE active=%u attempts=%u writes=%u message=%s\n",trackerLive.active,trackerLive.attempted,trackerLive.writes,trackerLive.message);}
    else if(!strcmp(line,"TRACKER LIVE START")){bool ok=!phone.state().phonePriority()&&trackerLiveStart(15);if(ok)screen=Screen::TrackerLiveRun;Serial.printf("HP_TRACKER_LIVE %s\n",ok?"STARTED":"FAILED");}
    else if(!strncmp(line,"TRACKER SOUND ",14)){char* end;unsigned long i=strtoul(line+14,&end,10);bool ok=end!=line+14&&!*end&&i<ReconCore::Capacity&&recon.targets[i].ble&&recon.targets[i].fresh(now)&&!attackStatus.active&&lab.mode==LabMode::Off&&!trackerLive.active&&!phone.state().phonePriority()&&gattTrackerSound(recon.targets[i].mac,recon.targets[i].addressType);Serial.printf("HP_TRACKER_SOUND %s\n",ok?"QUEUED":"FAILED");}
    else if(!strcmp(line,"ATTACKS")){screen=Screen::Attacks;menu=0;}
    else if(!strcmp(line,"ATTACK LIST")){for(unsigned i=0;i<unsigned(AttackMode::Count);++i)Serial.printf("HP_ATTACK_MODE %u %s\n",i,attackDefinitions[i].name);Serial.println("HP_ATTACK_END");}
    else if(!strcmp(line,"ATTACK TARGET ADD"))Serial.printf("HP_ATTACK_TARGET %s\n",attackListAdd()?"ADDED":"FAILED");
    else if(!strcmp(line,"ATTACK TARGET CLEAR")){attackListClear();Serial.printf("HP_ATTACK_TARGET count=%u\n",attackListCount());}
    else if(!strcmp(line,"ATTACK TARGET LIST")){AttackTarget target;for(unsigned i=0;attackListGet(i,target);++i)Serial.printf("HP_ATTACK_TARGET %u ap=%s client=%s selected=%u channel=%u ssid=%s\n",i,macText(target.bssid).c_str(),macText(target.client).c_str(),target.hasClient,target.channel,target.ssid);Serial.println("HP_ATTACK_TARGET_END");}
    else if(!strcmp(line,"ATTACK USELIST 0")||!strcmp(line,"ATTACK USELIST 1")){bool ok=!attackStatus.active;if(ok)attackOptions.useList=line[15]=='1';Serial.printf("HP_ATTACK %s\n",ok?"OK":"BUSY");}
    else if(!strncmp(line,"ATTACK MAC ",11)||!strncmp(line,"ATTACK CLIENTMAC ",17)){bool client=!strncmp(line,"ATTACK CLIENTMAC ",17);uint8_t mac[6];bool ok=!attackStatus.active&&parseMac(line+(client?17:11),mac)&&(!client||attackOptions.target.hasAp);if(ok){if(client){memcpy(attackOptions.target.client,mac,6);attackOptions.target.hasClient=true;}else{memcpy(attackOptions.target.bssid,mac,6);attackOptions.target.hasAp=true;attackOptions.target.hasClient=false;}}Serial.printf("HP_ATTACK %s\n",ok?"OK":"FAILED");}
    else if(!strcmp(line,"ATTACK STATUS")){
      auto& t=attackOptions.target;Serial.printf("HP_ATTACK active=%u mode=%u accepted=%lu errors=%lu driver=%d adapter=%u challenges=%lu responses=%lu message=%s\n",attackStatus.active,unsigned(attackStatus.mode),(unsigned long)attackStatus.accepted,(unsigned long)attackStatus.errors,attackStatus.lastError,rawFrameAdapterLinked(),(unsigned long)attackStatus.challenges,(unsigned long)attackStatus.responses,attackStatus.message);
      Serial.printf("HP_ATTACK_TARGET ap=%u bssid=%s channel=%u client=%s time=%u rate=%u ssid=%s\n",t.hasAp,macText(t.bssid).c_str(),t.channel,t.hasClient?macText(t.client).c_str():"broadcast",attackOptions.durationSeconds,attackOptions.packetsPerSecond,t.ssid);
    }
    else if(!strcmp(line,"ATTACK STOP")){attackStop();Serial.println("HP_ATTACK STOPPED");}
    else if(!strcmp(line,"ATTACK CLEAR CLIENT")){if(!attackStatus.active){attackOptions.target.hasClient=false;memset(attackOptions.target.client,0,6);}Serial.printf("HP_ATTACK %s\n",attackStatus.active?"BUSY":"CLIENT_CLEARED");}
    else if(!strncmp(line,"ATTACK SSID ",12)){
      size_t len=strlen(line+12);bool ok=!attackStatus.active&&len&&len<=32;
      if(ok)memcpy(attackOptions.target.ssid,line+12,len+1);Serial.printf("HP_ATTACK %s\n",ok?"CONFIGURED":"FAILED");
    }
    else if(!strncmp(line,"ATTACK ",7)){
      char* argument=strrchr(line,' ');char* end=nullptr;unsigned long value=argument?strtoul(argument+1,&end,10):0;
      bool valid=argument&&end!=argument+1&&!*end&&!attackStatus.active;bool ok=false;
      if(valid&&!strncmp(line,"ATTACK AP ",10)&&argument==line+9)ok=attackSelectAp(value);
      else if(valid&&!strncmp(line,"ATTACK CLIENT ",14)&&argument==line+13)ok=attackSelectClient(value);
      else if(valid&&!strncmp(line,"ATTACK TIME ",12)&&argument==line+11&&value>=1&&value<=60){attackOptions.durationSeconds=value;ok=true;}
      else if(valid&&!strncmp(line,"ATTACK RATE ",12)&&argument==line+11&&value>=1&&value<=100){attackOptions.packetsPerSecond=value;ok=true;}
      else if(valid&&!strncmp(line,"ATTACK CHANNEL ",15)&&argument==line+14&&value>=1&&value<=11){attackOptions.target.channel=value;ok=true;}
      else if(valid&&!strncmp(line,"ATTACK DEST ",12)&&argument==line+11&&value>=1&&value<=11){attackOptions.target.destinationChannel=value;ok=true;}
      else if(valid&&!strncmp(line,"ATTACK START ",13)&&argument==line+12&&value<unsigned(AttackMode::Count)&&!phone.state().phonePriority()){pendingAttack=AttackMode(value);ok=attackStart(pendingAttack);if(ok)screen=Screen::AttackRun;}
      Serial.printf("HP_ATTACK %s\n",ok?"OK":"FAILED");
    }
    else if(!strcmp(line,"FILES")){screen=Screen::Files;irBrowsing=false;if(mp24::cardReady)files();}
    else if(!strcmp(line,"MMS CANCEL")){mmsCancel();Serial.println("HP_MMS CANCELLED");}
    else if(!strcmp(line,"MMS STATUS")){auto m=mmsStatus();Serial.printf("HP_MMS busy=%u success=%u bytes=%lu photos=%u expected=%lu http=%d elapsed=%lu message=%s\n",m.busy,m.success,(unsigned long)m.bytes,m.photos,(unsigned long)m.expected,m.http,(unsigned long)m.elapsedMs,m.message);}
    else if(!strncmp(line,"PHOTO OPEN ",11)){bool ok=!phone.state().phonePriority()&&!fileBusy()&&!mmsStatus().busy&&photoOpen(line+11);if(ok){photoReturn=Screen::Files;screen=Screen::Photo;}Serial.printf("HP_PHOTO %s\n",ok?"OK":"FAILED");}
    else if(!strncmp(line,"PHOTO WALLPAPER ",16)){bool ok=!phone.state().phonePriority()&&!fileBusy()&&!mmsStatus().busy&&wallpaperFromJpeg(line+16,preferences);Serial.printf("HP_PHOTO %s\n",ok?"OK":"FAILED");}
    else if(!strcmp(line,"PHONE MEMORY")){Serial.printf("HP_PHONE_MEMORY drafts_ready=%u drafts=%u calls_ready=%u calls=%u saved_calls=%u indexed=%u capacity=%u index_bytes=%u\n",draftsReady,drafts.count(),callsReady,recentCalls.count(),!callsDirty,messagesCount(),MessageIndex::Capacity,unsigned(sizeof(MessageSummary)*MessageIndex::Capacity));}
    else if(!strcmp(line,"MESSAGES")){openChats();Serial.printf("HP_MESSAGES ready=%u count=%u inbox=%u decoded=%u rejected=%u mms_receive=%d mms_fixed=%u status=%s\n",messagesReady(),messagesCount(),unsigned(phone.inboxOutcome()),phone.inboxDecoded(),phone.inboxRejected(),phone.mmsRetention(),phone.mmsRetentionChanged(),messagesStatus);}
    else if(!strcmp(line,"WALLPAPERS")){wallpaperList();screen=Screen::Wallpapers;menu=0;Serial.printf("HP_WALLPAPERS count=%u mode=%u path=%s\n",wallpaperCount(),wallpaperMode(),wallpaperSelectedPath());}
    else if(!strncmp(line,"WALLPAPER APPLY ",16)){bool ok=!phone.state().phonePriority()&&!fileBusy()&&wallpaperApply(line+16,preferences);Serial.printf("HP_WALLPAPER %s\n",ok?"OK":"FAILED");}
    else if(!strcmp(line,"WALLPAPER MATRIX")){wallpaperSelect(0,preferences);Serial.println("HP_WALLPAPER OK");}
    else if(!strcmp(line,"SETTINGS")){screen=Screen::Settings;menu=0;}
    else if(!strcmp(line,"CHANNELS")){screen=Screen::Channels;}
    else if(!strcmp(line,"ALERTS")){screen=Screen::Alerts;}
    else if(!strncmp(line,"THEME ",6)&&strlen(line)==7&&line[6]>='0'&&line[6]<'0'+ThemeCount){setTheme(line[6]-'0');Serial.printf("HP_THEME %u %s\n",themeIndex,theme().name);}
    else if(!strcmp(line,"TOOLKIT")){auto g=gattStatus();Serial.printf("HP_TOOLKIT theme=%u mode=%u lock=%u eapol=%lu probes=%lu disconnects=%lu wifi_alerts=%lu ble_alerts=%lu ssid_alerts=%lu pcap=%u records=%lu bytes=%lu drops=%lu sd_error=%u vendors=%lu gatt=%u busy=%u tx=%u\n",themeIndex,unsigned(radioMode),channelLock,(unsigned long)recon.eapolFrames,(unsigned long)recon.probes,(unsigned long)recon.traffic.disconnectFrames,(unsigned long)recon.traffic.disconnectAlerts,(unsigned long)recon.traffic.bleAlerts,(unsigned long)recon.ssidAlerts,storageStatus.recording,(unsigned long)storageStatus.records,(unsigned long)storageStatus.bytes,(unsigned long)storageStatus.drops,storageStatus.error,(unsigned long)storageStatus.vendors,g.connected,g.busy,unsigned(lab.mode));}
    else if(!strcmp(line,"STOP")){stopTools();Serial.println("HP_STOPPED");}
    else if(!strcmp(line,"LAB WIFI")||!strcmp(line,"LAB BLE")){bool ok=!phone.state().phonePriority()&&labStart(!strcmp(line,"LAB WIFI")?LabMode::WifiBeacon:LabMode::BleBeacon,channelLock?channelLock:1);if(ok){screen=Screen::Lab;menu=2;}Serial.printf("HP_LAB %s\n",ok?"STARTED":"FAILED");}
    else if(!strcmp(line,"LAB STATUS"))Serial.printf("HP_LAB mode=%u accepted=%lu errors=%lu message=%s\n",unsigned(lab.mode),(unsigned long)lab.accepted,(unsigned long)lab.errors,lab.message);
    else if(!strncmp(line,"MODE ",5)&&strlen(line)==6&&line[5]>='0'&&line[5]<='2'){auto n=networkStatus();if(attackStatus.active||gattStatus().busy||gattStatus().connected||lab.mode!=LabMode::Off||trackerLive.active||n.busy||n.connected||n.connecting||n.hotspot)Serial.println("HP_ERROR Stop active tool first");else{radioSetMode(RadioMode(line[5]-'0'));Serial.println("HP_MODE_OK");}}
    else if(!strncmp(line,"PCAP AP ",8)||!strncmp(line,"PCAP EAPOLAP ",13)){bool only=!strncmp(line,"PCAP EAPOLAP ",13);const char* value=line+(only?13:8);char* end;unsigned long i=strtoul(value,&end,10);bool ok=end!=value&&!*end&&i<ReconCore::Capacity&&recon.targets[i].accessPoint&&!recon.targets[i].ble&&recon.targets[i].fresh(now);if(ok){auto& t=recon.targets[i];captureStop();radioMode=RadioMode::Wifi;channelLock=t.channel;ok=startListening()&&captureStart(only,t.mac);}Serial.printf("HP_PCAP %s %s\n",ok?"STARTED":"FAILED",ok?storageStatus.path:"");}
    else if(!strcmp(line,"PCAP START")||!strcmp(line,"PCAP EAPOL")){bool ok=startListening()&&captureStart(!strcmp(line,"PCAP EAPOL"));Serial.printf("HP_PCAP %s %s\n",ok?"STARTED":"FAILED",ok?storageStatus.path:"");}
    else if(!strcmp(line,"PCAP STOP")){captureStop();Serial.printf("HP_PCAP SAVED %s bytes=%lu records=%lu drops=%lu error=%u\n",storageStatus.path,(unsigned long)storageStatus.bytes,(unsigned long)storageStatus.records,(unsigned long)storageStatus.drops,storageStatus.error);}
    else if(!strcmp(line,"TARGETS")){for(unsigned i=0;i<ReconCore::Capacity;++i){auto& t=recon.targets[i];if(t.used)Serial.printf("HP_TARGET %u %s %s type=%u rssi=%d family=%s name=%s live=%u age_ms=%lu\n",i,t.ble?"BLE":"WiFi",macText(t.mac).c_str(),t.addressType,t.signal.value(),dragon::familyName(t.match.family),t.name,t.fresh(now),(unsigned long)(now-t.last));}Serial.println("HP_TARGETS_END");}
    else if(!strncmp(line,"BLEAD ",6)){char* end;unsigned long i=strtoul(line+6,&end,10);if(end==line+6||*end||i>=ReconCore::Capacity||!recon.targets[i].used||!recon.targets[i].ble)Serial.println("HP_ERROR BLE target index");else{auto& t=recon.targets[i];Serial.printf("HP_AD %lu ",i);for(unsigned j=0;j<t.advertSize;++j)Serial.printf("%02X",t.advert[j]);Serial.println();}}
    else if(!strcmp(line,"GATT STATUS")){auto g=gattStatus();Serial.printf("HP_GATT connected=%u busy=%u rows=%u truncated=%u notifications=%lu message=%s\n",g.connected,g.busy,g.rows,g.truncated,(unsigned long)g.notifications,g.message);Serial.printf("HP_VALUE handle=%04X hex=",g.valueHandle);for(unsigned i=0;i<g.valueSize;++i)Serial.printf("%02X",g.value[i]);Serial.println();}
    else if(!strcmp(line,"GATT DUMP")){GattRow row;for(unsigned i=0;gattRow(i,row);++i)Serial.printf("HP_GATT_ROW %u %04X %s %s flags=%u\n",i,row.handle,row.service,row.uuid,row.flags);Serial.println("HP_GATT_END");}
    else if(!strcmp(line,"GATT STOP")){gattStop();Serial.println("HP_GATT_STOP");}
    else if(!strncmp(line,"GATT CONNECT ",13)){char* end;unsigned long i=strtoul(line+13,&end,10);bool ok=end!=line+13&&!*end&&i<ReconCore::Capacity&&recon.targets[i].ble&&recon.targets[i].fresh(now)&&!attackStatus.active&&lab.mode==LabMode::Off&&!trackerLive.active&&!phone.state().phonePriority()&&gattConnect(recon.targets[i].mac,recon.targets[i].addressType);Serial.printf("HP_GATT %s\n",ok?"QUEUED":"FAILED");}
    else if(!strncmp(line,"GATT READ ",10)||!strncmp(line,"GATT SUB ",9)||!strncmp(line,"GATT UNSUB ",11)){
      unsigned offset=!strncmp(line,"GATT READ ",10)?10:!strncmp(line,"GATT SUB ",9)?9:11;char* end;unsigned long handle=strtoul(line+offset,&end,16);bool ok=end!=line+offset&&!*end&&handle&&handle<=65535&&!phone.state().phonePriority();if(ok)ok=offset==10?gattRead(handle):gattSubscribe(handle,offset==9);Serial.printf("HP_GATT %s\n",ok?"QUEUED":"FAILED");}
    else if(!strncmp(line,"GATT WRITE ",11)){
      char* end;unsigned long handle=strtoul(line+11,&end,16);uint8_t bytes[64];size_t size=0;bool ok=end!=line+11&&*end==' '&&handle&&handle<=65535&&!phone.state().phonePriority();
      if(ok){const char* hex=end+1;size_t length=strlen(hex);ok=length&&length%2==0&&length<=128;for(size_t i=0;ok&&i<length;i+=2){auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;};int a=digit(hex[i]),b=digit(hex[i+1]);if(a<0||b<0)ok=false;else bytes[size++]=(a<<4)|b;}}
      if(ok)ok=gattWrite(handle,bytes,size,true);Serial.printf("HP_GATT %s\n",ok?"QUEUED":"FAILED");}
    else if(!strncmp(line,"FILEINFO ",9)){
      const char* relative=line+9;if(!safeSdPath((String("/hackerphone/")+relative).c_str()))Serial.println("HP_FILE_ERROR path");else{File f=SD.open(String("/hackerphone/")+relative,FILE_READ);if(!f||f.isDirectory())Serial.println("HP_FILE_ERROR missing");else Serial.printf("HP_FILEINFO %lu\n",(unsigned long)f.size());f.close();}}
    else if(!strncmp(line,"FILECHUNK ",10)){
      char* separator=strrchr(line+10,' ');if(!separator){Serial.println("HP_FILE_ERROR syntax");continue;}*separator=0;char* end;unsigned long offset=strtoul(separator+1,&end,10);
      if(end==separator+1||*end||!safeSdPath((String("/hackerphone/")+(line+10)).c_str())){Serial.println("HP_FILE_ERROR path/offset");continue;}
      File f=SD.open(String("/hackerphone/")+(line+10),FILE_READ);if(!f||f.isDirectory()||offset>f.size()||!f.seek(offset)){Serial.println("HP_FILE_ERROR read");f.close();continue;}
      uint8_t bytes[1024];int got=f.read(bytes,std::min<size_t>(sizeof(bytes),f.size()-offset));f.close();if(got<0){Serial.println("HP_FILE_ERROR IO");continue;}Serial.printf("HP_CHUNK %lu %d\n",offset,got);Serial.write(bytes,got);Serial.println("\nHP_CHUNK_END");}
    else if(!strcmp(line,"RECON"))startRecon();
    else if(!strcmp(line,"PAUSE")){attackStop();radioStop();}
    else if(!strcmp(line,"HARDWARE"))screen=Screen::Diagnostics;
    else if(!strcmp(line,"RETRYMODEM"))phone.begin(now);
    else if(!strcmp(line,"SDTEST")){
      bool ok=mp24::cardReady;char path[80];snprintf(path,sizeof(path),"/hackerphone/selftest-%08lx.tmp",(unsigned long)now);
      if(ok&&!SD.exists("/hackerphone"))ok=SD.mkdir("/hackerphone");
      if(ok&&SD.exists(path))ok=false;
      bool created=false;const char payload[]="HackerPhone dedicated SD write/read test\n";
      if(ok){File f=SD.open(path,FILE_WRITE);created=bool(f);ok=created&&f.write((const uint8_t*)payload,sizeof(payload))==sizeof(payload);f.flush();f.close();}
      if(ok){File f=SD.open(path);char readback[sizeof(payload)]{};ok=f&&f.size()==sizeof(payload)&&f.readBytes(readback,sizeof(readback))==sizeof(payload)&&!memcmp(readback,payload,sizeof(payload));f.close();}
      if(created)SD.remove(path);
      Serial.printf("HP_SDTEST %s\n",ok?"PASS":"FAIL");
    }
    else if(!strcmp(line,"SCREEN")){render(now);Serial.setTxTimeoutMs(250);Serial.printf("HP_SCREEN 160 128 40960\n");Serial.flush();uint8_t row[320];bool ok=true;for(int y=0;y<128;++y){for(int x=0;x<160;++x){uint16_t pixel=mp24::frame.readPixel(x,y);row[x*2]=pixel>>8;row[x*2+1]=pixel;}if(Serial.write(row,sizeof(row))!=sizeof(row)){ok=false;break;}}Serial.print(ok?"\nHP_SCREEN_END\n":"\nHP_SCREEN_ERROR Short USB write\n");Serial.setTxTimeoutMs(20);}
    else Serial.println("Commands: INFO HOME RECON PAUSE HARDWARE RETRYMODEM SCREEN");
  }
}
void setup(){
  preferences.begin("hackerphone",false);themeIndex=preferences.getUChar("theme",ThemeCount-1)%ThemeCount;bleActiveScan=preferences.getBool("bleactive",false);
  contactsReady=loadContacts(contactStorage,contacts,contactGeneration);
  cellularPassword=preferences.getString("cellpass","");if(cellularPassword.length()<8){const char* alphabet="abcdefghjkmnpqrstuvwxyz23456789";cellularPassword="";for(unsigned i=0;i<12;++i)cellularPassword+=alphabet[esp_random()%strlen(alphabet)];preferences.putString("cellpass",cellularPassword);}
  Serial.setRxBufferSize(2048);Serial.begin(115200);Serial.setTxTimeoutMs(20);Serial.setDebugOutput(true);
  delay(250);Serial.println("HP_STAGE usb");
  ready=mp24::begin();
  if(!ready){Serial.println("HP_FAIL framebuffer");return;}
  irBegin();ledsStart();tonesBegin();musicBegin(preferences.getUChar("volume",35),preferences.getBool("repeat",false));
  auto& f=mp24::frame;f.fillSprite(TFT_BLACK);f.setSwapBytes(true);f.pushImage((160-bwmWidth)/2,7,bwmWidth,bwmHeight,bwmPixels);text(44,91,"HACKERPHONE");text(19,107,"Engineering preview",theme().muted);mp24::present();
  storageBegin();wallpaperBegin(preferences);messagesBegin();draftsReady=loadDrafts(draftStorage,drafts,draftGeneration);callsReady=loadCalls(callStorage,recentCalls,callGeneration);
  if(draftsReady&&!draftGeneration){String oldText=preferences.getString("draft",""),oldPeer=preferences.getString("draftto","");
    if(oldText.length()){draftCandidate=drafts;if(draftCandidate.set(oldPeer.c_str(),oldText.c_str())&&saveDrafts(draftStorage,draftCandidate,draftGeneration))drafts=draftCandidate;else draftsReady=false;}}
  savedDraft=message;savedRecipient=recipient;mp24::modemBegin();delay(1200);Serial.println("HP_READY MP24 engineering preview 0.9.0-dev");
}
void loop(){if(!ready){serialCommands(millis());delay(10);return;}uint32_t now=millis();mp24::modemPoll(phone,now);serialCommands(now);now=millis();key(mp24::key(now),now);if(securityActive&&(screen==Screen::Tools||screen==Screen::Attacks)){screen=Screen::Security;menu=securitySelection;}if(!shuttingDown)mp24::batteryTick(now);now=millis();
  auto pe=powerButton.update(mp24::powerPressed(),now);
  if(!shuttingDown&&pe==PowerEvent::Lock){locked=!locked;mp24::backlight(!locked);}
  if(!shuttingDown&&pe==PowerEvent::Shutdown){shuttingDown=true;shutdownAt=now;mmsCancel();fileCancel();locked=false;stopTools();musicStop();nextMusic=0;if(logging){session.flush();session.close();logging=false;}preferences.putUChar("volume",musicStatus().volume);voiceStop();cellularStop();mp24::backlight(true);}
  if(shuttingDown){if(!cellularOwnsModem()&&!modemPowerdown){mp24::modemShutdown();modemPowerdown=true;}musicTick();ledsTick(now,false,true);if(uint32_t(now-shutdownAt)>3000&&!musicStatus().busy&&!networkStatus().busy&&!voiceStatus().busy&&!cellularOwnsModem()){if(!cutRequested)cutRequested=mp24::powerCut();if(cutRequested&&!mp24::powerPressed()){mp24::backlight(false);esp_sleep_enable_ext0_wakeup(GPIO_NUM_2,1);Serial.flush();esp_deep_sleep_start();}}if(uint32_t(now-lastDraw)>100){lastDraw=now;render(now);}delay(5);return;}
  if(volumeSaveAt&&uint32_t(now-volumeSaveAt)>1500){preferences.putUChar("volume",musicStatus().volume);volumeSaveAt=0;}
  if(nextMusic&&!musicStatus().busy){int step=nextMusic;nextMusic=0;musicNext(step);}
  if(phone.state().phonePriority()){irStop();trackerLiveStop();attackStop();networkStop();if(radioRunning)radioStop();if(lab.mode!=LabMode::Off)labStop();auto gs=gattStatus();if(gs.busy||gs.connected)gattStop();if(phone.state().call==Call::Ringing)screen=Screen::Incoming;}
  static uint32_t lastSms=0,lastEvents=0;static bool wasRinging=false,wasCapture=false;
  bool ringing=phone.state().call==Call::Ringing;if(ringing&&!wasRinging)ledsNotify(0,now);wasRinging=ringing;
  if(phone.state().inboxNotifications!=lastSms){lastSms=phone.state().inboxNotifications;ledsNotify(1,now);}
  if(recon.eventCount!=lastEvents){lastEvents=recon.eventCount;ledsNotify(2,now);}
  if(wasCapture&&!storageStatus.recording){ledsNotify(3,now);if(toneEnabled&8)tonePreview(3);}wasCapture=storageStatus.recording;
  if(message!=observedDraft||recipient!=observedRecipient){observedDraft=message;observedRecipient=recipient;draftAt=now;}
  if(uint32_t(now-draftAt)>2000&&(message!=savedDraft||recipient!=savedRecipient)){draftAt=now;persistDraft();}
  if(smsSubmitted&&!smsDraftCleared&&phone.state().smsOutcome==Outcome::Accepted){
    bool saved=true;
    if(message==submittedText&&recipient==submittedPeer){message="";smsCursor=0;saved=persistDraft();}
    int d=drafts.find(submittedPeer.c_str());if(d>=0&&submittedText==drafts.at(d)->text){draftCandidate=drafts;draftCandidate.set(submittedPeer.c_str(),"");saved=saveDrafts(draftStorage,draftCandidate,draftGeneration);if(saved)drafts=draftCandidate;}
    smsDraftCleared=saved;
  }
  if(recentCalls.observe(phone.state(),now))callsDirty=true;
  if(callsReady&&callsDirty&&!phone.state().phonePriority()&&uint32_t(now-callsSaveAt)>2000){callsSaveAt=now;if(saveCalls(callStorage,recentCalls,callGeneration))callsDirty=false;}
  messagesTick(phone,now,!mmsStatus().busy);mmsTick(phone.state());
  tonesTick(phone.state(),now,recon.eventCount);voiceTick(phone.state());musicTick();ledsTick(now,locked);fileTick(now);if(!phone.state().phonePriority())browseTick();
  if(cellularShare){auto c=cellularStatus();auto n=networkStatus();if(!c.connected||!n.hotspot){cellularShare=false;networkTether(false);if(n.hotspot)networkStop();}else if(!n.tethered)networkTether(true,c.dns);}
  radioTick(now);csiTick(now);trackerLiveTick(now);labTick(now);attackTick(now);irTick(now);networkTick(now);storageTick(now);saveTargets(now);sampleRates(now);missionTick(now);
  if(uint32_t(now-lastDraw)>=100){lastDraw=now;render(now);}delay(2);
}
