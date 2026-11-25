#pragma once
#include <coredecls.h>

namespace openerIdentity {
// Write and verify the next exclusive upper bound before using any of its codes.
// The original bench journal may continue independently under its original ID.
struct Record { uint32_t chip, generation, id, limit, checksum; };
constexpr uint32_t codeEnd = 1UL << 28;
constexpr uint32_t batch = 128;
static const char *const paths[] = {"/hk-opener-a","/hk-opener-b"};
static int active = -1;
static Record saved{};
static uint32_t legacyId;
static bool verified(const Record &r) {
    return r.chip == ESP.getChipId() && r.id && r.limit <= codeEnd &&
        !(r.limit % batch) && r.checksum == crc32(&r,offsetof(Record,checksum));
}
static bool read(int slot, Record &r) {
    File f = SPIFFS.open(paths[slot],"r");
    return f && f.size()==sizeof(r) && f.read(reinterpret_cast<uint8_t*>(&r),sizeof(r))==sizeof(r) && verified(r);
}
static bool load() {
    bool damaged=false;
    unsigned count=0;
    uint32_t generations[2]{};
    for (int i=0;i<2;++i) {
        if (!SPIFFS.exists(paths[i])) continue;
        Record r;
        if (!read(i,r)) { damaged=true; continue; }
        generations[count++]=r.generation;
        if (active<0 || int32_t(r.generation-saved.generation)>0) { active=i; saved=r; }
    }
    if (count==2 && generations[0]-generations[1]!=1 && generations[1]-generations[0]!=1) return false;
    if (count==1) {
        // The missing or interrupted peer can conceal at most one newer
        // reservation. Burn that entire range before another code is issued.
        if (saved.limit>codeEnd-batch) return false;
        saved.limit+=batch;
    }
    // The first write always targets A. No codes can have been issued until
    // the first reservation was verified in B. A sealed journal is checked
    // separately before permitting any fresh identity.
    return count!=0 || !damaged || (SPIFFS.exists(paths[0]) && !SPIFFS.exists(paths[1]));
}
static bool persist(uint32_t id,uint32_t limit) {
    Record r{ESP.getChipId(),saved.generation+1,id,limit,0};
    r.checksum=crc32(&r,offsetof(Record,checksum));
    int slot = active == 0 ? 1 : 0;
    File f=SPIFFS.open(paths[slot],"w");
    if (!f || f.write(reinterpret_cast<const uint8_t*>(&r),sizeof(r))!=sizeof(r)) return false;
    f.close();
    Record check;
    if (!read(slot,check) || memcmp(&r,&check,sizeof(r))) return false;
    saved=r; active=slot; return true;
}
static bool generate() {
    uint32_t stock[3] = {};
    if (SPIFFS.exists("/sec2id.dat")) {
        File f = SPIFFS.open("/sec2id.dat","r");
        if (!f || f.size()!=sizeof(stock) || f.read(reinterpret_cast<uint8_t*>(stock),sizeof(stock))!=sizeof(stock) ||
            stock[0]!=0x4f473201 || stock[2]!=~stock[1]) return false;
    }
    for (unsigned attempt=0;attempt<16;++attempt) {
        const uint32_t id=((RANDOM_REG32 & 0x7f7fU)<<16)|0x2908U;
        if (id!=stock[1] && id!=legacyId && id!=saved.id) return persist(id,saved.limit);
    }
    return false;
}
static bool reserve(uint32_t &first,uint32_t &end) {
    if (active<0 || saved.limit>codeEnd-batch) return false;
    const uint32_t start=saved.limit;
    if (!persist(saved.id,start+batch)) return false;
    first=start; end=saved.limit; return true;
}
}
