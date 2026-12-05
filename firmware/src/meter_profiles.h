#pragma once
#include <stdint.h>
#include <string.h>
namespace meters {
enum class Kind:uint8_t{SIGNED_INT,FLOAT32};
struct Field { const char* name; uint16_t address; uint8_t words; double scale; Kind kind=Kind::SIGNED_INT; };
constexpr Field ws100[] = {
 {"voltage_v",0x100,2,.001},{"current_a",0x102,2,.001},{"active_power_w",0x104,2,1},
 {"apparent_power_va",0x106,2,1},{"reactive_power_var",0x108,2,1},{"frequency_hz",0x10a,1,.1},
 {"power_factor",0x10b,1,.001},{"energy_import_kwh",0x10e,2,.01},{"energy_export_kwh",0x118,2,.01}
};
inline double decode(const Field& f,const uint8_t* p) {
 uint32_t u=(uint32_t(p[0])<<8)|p[1];
 if(f.words==2) u=(u<<16)|(uint32_t(p[2])<<8)|p[3];
 if(f.kind==Kind::FLOAT32){float v=0;memcpy(&v,&u,sizeof(v));return double(v)*f.scale;}
 int64_t v=u;
 if(f.words==2 && (u&0x80000000u)) v-=0x100000000LL;
 if(f.words==1 && (u&0x8000u)) v-=0x10000LL;
 return v*f.scale;
}
}
