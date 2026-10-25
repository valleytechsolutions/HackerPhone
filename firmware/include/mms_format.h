#pragma once
#include <stdint.h>
#include <stddef.h>
namespace hackerphone {
constexpr size_t MmsMaxBytes=1024*1024;
struct MmsNotice {char location[384]{},transaction[80]{},sender[48]{};};
struct MmsPhoto {size_t offset=0,size=0;bool jpeg=false;};
bool mintMmsUrl(const char* url);
bool parseMmsRange(const char* value,size_t& first,size_t& last,size_t& total);
bool parseMmsNotice(const uint8_t* bytes,size_t size,MmsNotice& out);
// Bounded OMA binary multipart, JPEG/PNG attachments only; no SMIL execution.
bool parseMmsPhotos(const uint8_t* bytes,size_t size,MmsPhoto out[8],unsigned& count);
}
