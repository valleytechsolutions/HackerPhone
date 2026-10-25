#include "wallpaper.h"
#include "sms_inbox.h"
#include <string.h>
namespace hackerphone {
static uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
bool validWallpaper(const uint8_t* b,size_t n){return b&&n==WallpaperBytes&&!memcmp(b,"HPW1",4)&&b[4]==160&&b[5]==0&&b[6]==86&&b[7]==0&&u32(b+8)==WallpaperBytes-16&&u32(b+12)==smsFingerprint(b+16,n-16);}
}
