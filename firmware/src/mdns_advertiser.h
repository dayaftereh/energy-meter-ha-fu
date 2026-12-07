#pragma once
// Minimal bounded DNS-SD/mDNS responder for W5500 EthernetUDP.
// On-link multicast only, no network configuration writes.
#include <Arduino.h>
#include <Ethernet.h>
#include <EthernetUdp.h>
#include <stdint.h>
#include <string.h>

class EnergyMdns {
 public:
  static constexpr uint16_t PORT=5353;
  static constexpr uint32_t TTL=120;
  bool begin(const char* mac,const IPAddress& ip) {
    char ident[13]; unsigned j=0;
    for(const char* p=mac;*p && j<12;p++) {
      const char c=*p;
      if((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'))
        ident[j++]=(c>='A'&&c<='F')?c+32:c;
    }
    if(j!=12)return false;
    ident[12]=0;
    snprintf(host_,sizeof(host_),"energy-meter-%s.local",ident);
    snprintf(instance_,sizeof(instance_),"Energy Meter %s._energy-meter._tcp.local",ident);
    strncpy(mac_,mac,sizeof(mac_)-1);mac_[sizeof(mac_)-1]=0;
    ip_=ip;
    if(!udp_.beginMulticast(IPAddress(224,0,0,251),PORT))return false;
    ready_=true;
    next_announce_ms_=millis()+1000;
    return true;
  }
  void stop(){udp_.stop();ready_=false;}
  void tick(const IPAddress& ip) {
    if(!ready_)return;
    if(ip!=ip_) {ip_=ip;announce();}
    int size=udp_.parsePacket();
    if(size>0){
      uint8_t q[512]; int n=udp_.read(q,sizeof(q));
      while(udp_.available()>0)udp_.read();
      // Ignore answers, malformed queries, packets exceeding bounded buffer.
      if(size<=int(sizeof(q))&&n==size&&matches(q,n))send();
    }
    if(int32_t(millis()-next_announce_ms_)>=0){
      announce();
      next_announce_ms_=millis()+60000;
    }
  }
  bool ready()const{return ready_;}
 private:
  EthernetUDP udp_;
  bool ready_=false;
  IPAddress ip_;
  uint32_t next_announce_ms_=0;
  char host_[52]{},instance_[100]{},mac_[19]{};
  const char* service_="_energy-meter._tcp.local";
  const char* browse_="_services._dns-sd._udp.local";

  static bool decode_name(const uint8_t* b,int n,int& p,char* out,unsigned max){
    int cursor=p,after=-1,hops=0;unsigned used=0;
    while(cursor<n&&hops++<64){
      const uint8_t len=b[cursor++];
      if(!len){if(after<0)p=cursor;else p=after;out[used]=0;return true;}
      if((len&0xc0)==0xc0){
        if(cursor>=n)return false;
        int target=((len&0x3f)<<8)|b[cursor++];
        if(target>=n)return false;
        if(after<0)after=cursor;
        cursor=target;continue;
      }
      if((len&0xc0)!=0||len>63||cursor+len>n||used+len+2>max)return false;
      if(used)out[used++]='.';
      for(unsigned j=0;j<len;j++){
        char c=char(b[cursor++]);
        out[used++]=(c>='A'&&c<='Z')?c+32:c;
      }
    }
    return false;
  }
  static bool eq_name(const char* x,const char* y){
    while(*x&&*y){
      char a=*x++,b=*y++;
      if(a>='A'&&a<='Z')a+=32;
      if(b>='A'&&b<='Z')b+=32;
      if(a!=b)return false;
    }
    return *x==*y;
  }
  bool matches(const uint8_t* q,int n)const{
    if(n<12||(q[2]&0x80)||(q[3]&0x0f))return false;
    const unsigned qd=(unsigned(q[4])<<8)|q[5];
    if(qd<1||qd>12)return false;
    int pos=12;
    for(unsigned i=0;i<qd;i++){
      char query[128];
      if(!decode_name(q,n,pos,query,sizeof(query))||pos+4>n)return false;
      const unsigned qt=(unsigned(q[pos])<<8)|q[pos+1];
      const unsigned qc=(unsigned(q[pos+2])<<8)|q[pos+3];
      pos+=4;
      if((qc&0x7fff)!=1)continue;
      const bool ptr=(qt==12||qt==255);
      const bool special=(qt==1||qt==16||qt==33||qt==255);
      if((ptr&&(eq_name(query,service_)||eq_name(query,browse_)))||
          (special&&(eq_name(query,instance_)||eq_name(query,host_))))return true;
    }
    return false;
  }
  struct Packet{
    uint8_t b[512]{};unsigned n=12;bool ok=true;
    void byte(uint8_t v){if(n>=sizeof(b)){ok=false;return;}b[n++]=v;}
    void word(uint16_t v){byte(v>>8);byte(v);}
    void dword(uint32_t v){word(v>>16);word(uint16_t(v));}
    void name(const char* text){
      const char* p=text;
      while(*p){
        const char* dot=strchr(p,'.');unsigned len=dot?unsigned(dot-p):unsigned(strlen(p));
        if(!len||len>63){ok=false;return;}
        byte(uint8_t(len));
        for(unsigned i=0;i<len;i++)byte(uint8_t(p[i]));
        if(!dot){byte(0);return;}p=dot+1;
      }
      byte(0);
    }
    void rr(const char* owner,uint16_t type,bool unique,uint16_t len){
      name(owner);word(type);word(unique?0x8001:0x0001);dword(TTL);word(len);
    }
  };
  void send(){
    Packet p;
    // DNS response authoritative, 5 answers: browse PTR, service PTR,
    // service SRV, TXT, host A. Name payloads are uncompressed.
    p.b[2]=0x84;p.b[3]=0x00;p.b[7]=5;
    // uncompressed DNS wire length is textual length + 2.
    const auto wl=[](const char* x)->uint16_t{return uint16_t(strlen(x)+2);};
    p.rr(browse_,12,false,wl(service_));p.name(service_);
    p.rr(service_,12,false,wl(instance_));p.name(instance_);
    p.rr(instance_,33,true,uint16_t(6+wl(host_)));
    p.word(0);p.word(0);p.word(80);p.name(host_);
    const char* txt1="path=/api/v1/info";
    const char* txt2="api=1";
    char txt3[32];snprintf(txt3,sizeof(txt3),"mac=%s",mac_);
    uint16_t txtlen=uint16_t(3+strlen(txt1)+strlen(txt2)+strlen(txt3));
    p.rr(instance_,16,true,txtlen);
    p.byte(uint8_t(strlen(txt1)));for(const char* x=txt1;*x;x++)p.byte(*x);
    p.byte(uint8_t(strlen(txt2)));for(const char* x=txt2;*x;x++)p.byte(*x);
    p.byte(uint8_t(strlen(txt3)));for(const char* x=txt3;*x;x++)p.byte(*x);
    p.rr(host_,1,true,4);
    for(unsigned i=0;i<4;i++)p.byte(ip_[i]);
    if(!p.ok)return;
    if(udp_.beginPacket(IPAddress(224,0,0,251),PORT)){
      udp_.write(p.b,p.n);udp_.endPacket();
    }
  }
  void announce(){send();}
};
