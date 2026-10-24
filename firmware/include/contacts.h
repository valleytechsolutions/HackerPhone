#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hackerphone {
struct Contact { char name[25]{},number[22]{}; };
// Fixed-size, versioned records. No SD card or modem access is needed.
class ContactBook {
 public:
  static constexpr unsigned Capacity=64, RecordSize=47, BlobSize=16+Capacity*RecordSize;
  unsigned count() const{return count_;}
  const Contact* at(unsigned index) const{return index<count_?&entries_[index]:nullptr;}
  bool set(unsigned index,const char* name,const char* number);
  bool erase(unsigned index);
  int find(const char* number) const;
  void encode(uint8_t* bytes,uint32_t generation) const;
  bool decode(const uint8_t* bytes,size_t size,uint32_t& generation);
 private:
  Contact entries_[Capacity]{};
  unsigned count_=0;
};
struct ContactStorage {
  virtual ~ContactStorage()=default;
  virtual size_t read(unsigned slot,uint8_t* bytes,size_t capacity)=0;
  virtual bool write(unsigned slot,const uint8_t* bytes,size_t size)=0;
};
// Alternate NVS blobs, verify before selecting the new generation. A failed
// write leaves the previous valid copy available after a power interruption.
bool loadContacts(ContactStorage& storage,ContactBook& book,uint32_t& generation);
bool saveContacts(ContactStorage& storage,const ContactBook& book,uint32_t& generation);
}
