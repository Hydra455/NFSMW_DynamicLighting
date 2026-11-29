#pragma once

namespace NativeLampState {
struct OverrideRow { uint16_t section,instance,flags; };
static_assert(sizeof(OverrideRow)==6);
uintptr_t tableSlot=0,countSlot=0;
bool attempted=false,reported=false;
std::vector<OverrideRow> snapshot;
unsigned lastMatched=0;

bool Read(uintptr_t address,void* destination,size_t size) {
    SIZE_T copied=0;
    return address&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),destination,size,&copied)&&copied==size;
}

void Install() {
    if(attempted)return;
    attempted=true;
    BYTE* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto nt=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    const BYTE* text=nullptr; size_t size=0;
    auto sections=IMAGE_FIRST_SECTION(nt);
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i) {
        if(!memcmp(sections[i].Name,".text",5)) {
            text=base+sections[i].VirtualAddress;
            size=sections[i].Misc.VirtualSize;
            break;
        }
    }
    if(!text||!size)return;
    const BYTE pattern[]{
        0x3d,0x08,0x41,0x03,0x00,0x75,0x33,0x8d,0x45,0x08,0xa3,
        0,0,0,0,0xb8,0xab,0xaa,0xaa,0xaa,0xf7,0x65,0x04,0xc1,0xea,0x02,
        0x89,0x15,0,0,0,0,0xe8
    };
    const BYTE* found=nullptr;
    for(size_t i=0;i+sizeof(pattern)<=size;++i) {
        if(text[i]!=pattern[0])continue;
        if(memcmp(text+i,pattern,11)||memcmp(text+i+15,pattern+15,13)||text[i+32]!=0xe8)continue;
        if(found) { Log("Native lamp state: ambiguous scenery loader signature");return; }
        found=text+i;
    }
    if(!found) { Log("Native lamp state: scenery loader not recognized");return; }
    uint32_t ptr=0,count=0;
    memcpy(&ptr,found+11,4); memcpy(&count,found+28,4);
    if(count!=ptr+4||ptr%4) { Log("Native lamp state: unexpected table layout");return; }
    bool valid=false;
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i) {
        if(!(sections[i].Characteristics&IMAGE_SCN_MEM_WRITE))continue;
        uintptr_t start=reinterpret_cast<uintptr_t>(base)+sections[i].VirtualAddress;
        size_t length=sections[i].Misc.VirtualSize;
        if(ptr>=start&&length>=8&&ptr-start<=length-8) { valid=true;break; }
    }
    if(!valid) { Log("Native lamp state: scenery table globals outside writable image data");return; }
    tableSlot=ptr;countSlot=count;
    Log("Native lamp state: read-only scenery override table resolved");
}

void Poll() {
    if(!tableSlot||lampOverrideOwners.empty())return;
    uint32_t table=0,count=0;
    if(!Read(tableSlot,&table,sizeof(table))||!Read(countSlot,&count,sizeof(count)))return;
    if(!table||!count) {
        if(!table&&!count&&!nativeDisabledOwners.empty()) {
            nativeDisabledOwners.clear();streetSelections.clear();framePackets.clear();
            Log("Native lamp state: override table unloaded");
        }
        reported=false;lastMatched=0;
        return;
    }
    if(count>65536)return;
    snapshot.resize(count);
    if(!Read(table,snapshot.data(),snapshot.size()*sizeof(OverrideRow)))return;
    uint32_t tableAfter=0,countAfter=0;
    if(!Read(tableSlot,&tableAfter,4)||!Read(countSlot,&countAfter,4)||table!=tableAfter||count!=countAfter)return;
    std::unordered_set<uint64_t> next;
    unsigned matched=0;
    for(const auto& entry:lampOverrideOwners) {
        if(!entry.second||entry.first>=count)continue;
        const auto& row=snapshot[entry.first];
        if(LampOwnerKey(row.section,row.instance)!=entry.second)continue;
        ++matched;
        if(row.flags&0x10)next.insert(entry.second);
    }
    if(!reported||lastMatched!=matched) {
        Log("Native lamp state: records=%u verified=%u/%zu",count,matched,lampOverrideOwners.size());
        reported=true;lastMatched=matched;
    }
    if(next!=nativeDisabledOwners) {
        unsigned broken=0,restored=0;
        for(auto key:next)if(!nativeDisabledOwners.count(key)) {
            ++broken; Log("Native lamp destroyed: section=%u instance=%u",static_cast<unsigned>(key>>32),static_cast<unsigned>(key));
        }
        for(auto key:nativeDisabledOwners)if(!next.count(key)) {
            ++restored; Log("Native lamp restored: section=%u instance=%u",static_cast<unsigned>(key>>32),static_cast<unsigned>(key));
        }
        nativeDisabledOwners.swap(next);
        streetSelections.clear();framePackets.clear();
        Log("Native lamp state: destroyed=%u restored=%u disabled=%zu",broken,restored,nativeDisabledOwners.size());
    }
}
}
