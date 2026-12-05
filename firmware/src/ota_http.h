// OTA REST transfer: only included with the isolated ota_lab partition layout.
// Hardware never accepts an unsigned firmware image.
#pragma once
#if defined(ENERGY_METER_OTA_LAB)
#include <Arduino.h>
#include <Ethernet.h>
#include <LittleFS.h>
#include <PicoOTA.h>
#include <bearssl/bearssl_hash.h>
#include <bearssl/bearssl_rsa.h>
#include "ota_public_key.h"

static constexpr size_t OTA_UPLOAD_MAX=1966080u;
static constexpr size_t OTA_MIN_BINARY=16384u;
static uint32_t ota_restart_due=0;
static uint32_t ota_success_count=0,ota_reject_count=0;
static const char* ota_last_reason="idle";
static bool ota_upload_busy=false;

static void ota_json(EthernetClient& c,int code,const char* error){
 c.print(code==200?"HTTP/1.1 200 OK\r\n":code==400?"HTTP/1.1 400 Bad Request\r\n":
         code==403?"HTTP/1.1 403 Forbidden\r\n":"HTTP/1.1 500 Internal Server Error\r\n");
 c.print("Content-Type: application/json\r\nCache-Control: no-store\r\nConnection: close\r\n");
 c.print("X-Content-Type-Options: nosniff\r\n\r\n");
 if(code==200)c.print("{\"ok\":true,\"status\":\"staged\",\"reboot_in_ms\":3000}\n");
 else {c.print("{\"ok\":false,\"error\":\"");c.print(error);c.println("\"}");}
 c.flush();
}
static bool ota_ascii_eq(const char* a,const char* b){return strcmp(a,b)==0;}
static bool ota_handle_post(EthernetClient& c){
 ota_last_reason="receiving";
 const uint32_t start=millis();
 unsigned headers_bytes=0;
 size_t body_len=0;
 bool headers_done=false,board_good=false,origin_good=true,ctype_good=false;
 while(c.connected() && uint32_t(millis()-start)<3500 && headers_bytes<1600){
   char line[160]={0};size_t n=0;
   while(c.connected() && uint32_t(millis()-start)<3500 && n<sizeof(line)-1){
     if(!c.available()){delay(1);continue;}
     char ch=c.read();headers_bytes++;
     if(ch=='\n')break;
     if(ch!='\r')line[n++]=ch;
   }
   if(!n){headers_done=true;break;}
   if(!strncasecmp(line,"Content-Length:",15)){
     char* end=nullptr;unsigned long v=strtoul(line+15,&end,10);
     if(!end||(*end && *end!=' '))body_len=0;
     else body_len=static_cast<size_t>(v);
   }
   if(!strncasecmp(line,"Content-Type:",13)){
     const char* p=line+13;while(*p==' ')p++;
     ctype_good=ota_ascii_eq(p,"application/octet-stream");
   }
   if(!strncasecmp(line,"X-OTA-Board:",12)){
     const char* p=line+12;while(*p==' ')p++;
     board_good=ota_ascii_eq(p,"energy-meter-ha-fu/rp2040-w5500");
   }
   if(!strncasecmp(line,"Origin:",7)){
     const char* p=line+7;while(*p==' ')p++;
     char expected[64];
     IPAddress ip=Ethernet.localIP();
     snprintf(expected,sizeof(expected),"http://%u.%u.%u.%u",ip[0],ip[1],ip[2],ip[3]);
     origin_good=ota_ascii_eq(p,expected);
   }
 }
 if(!headers_done||!board_good||!origin_good||!ctype_good||
    body_len<OTA_MIN_BINARY+OTA_KEY_BYTES||body_len>OTA_UPLOAD_MAX+OTA_KEY_BYTES){
   ota_reject_count++;ota_last_reason="headers_or_size";ota_json(c,400,ota_last_reason);
   c.stop();return true;
 }
 const size_t binary_size=body_len-OTA_KEY_BYTES;
 if(ota_upload_busy){ota_reject_count++;ota_json(c,403,"busy");c.stop();return true;}
 ota_upload_busy=true;
 const bool old_polling=polling_enabled;
 polling_enabled=false;
 // A flash config write can never run simultaneously with this single-thread
 // HTTP handler; allow the other core to finish one in-flight Modbus frame.
 delay(250);
 bool good=false;
 if(!LittleFS.begin()){
   ota_last_reason="filesystem";goto finish;
 }
 {
  // Overwrite any previous uncommitted attempt. A valid OTA command is only
  // written AFTER cryptographic verification.
  LittleFS.remove("firmware.bin");
  File file=LittleFS.open("firmware.bin","w");
  if(!file){ota_last_reason="open";goto finish;}
  br_sha256_context sha;
  br_sha256_init(&sha);
  uint8_t buf[512],sig[OTA_KEY_BYTES]={0};
  uint32_t last_rx=millis(),total_begin=last_rx;
  size_t received=0;
  while(received<binary_size){
   int avail=c.available();
   if(avail<=0){
    if(!c.connected()||uint32_t(millis()-last_rx)>4000||
       uint32_t(millis()-total_begin)>90000){ota_last_reason="short_upload";break;}
    delay(1);continue;
   }
   size_t chunk=min(size_t(avail),min(sizeof(buf),binary_size-received));
   size_t got=c.read(buf,chunk);
   if(!got)continue;
   if(file.write(buf,got)!=got){ota_last_reason="flash_write";break;}
   br_sha256_update(&sha,buf,got);
   received+=got;last_rx=millis();
  }
  file.flush();
  file.close();
  if(received!=binary_size)goto finish;
  size_t ns=0;uint32_t sig_start=millis();
  while(ns<OTA_KEY_BYTES && uint32_t(millis()-sig_start)<4000){
   if(c.available()){sig[ns++]=uint8_t(c.read());}
   else if(!c.connected())break;
   else delay(1);
  }
  if(ns!=OTA_KEY_BYTES){ota_last_reason="missing_signature";goto finish;}
  uint8_t digest[32],signed_digest[32];
  br_sha256_out(&sha,digest);
  br_rsa_public_key pub={OTA_RSA_N,sizeof(OTA_RSA_N),OTA_RSA_E,sizeof(OTA_RSA_E)};
  const auto verify=br_rsa_pkcs1_vrfy_get_default();
  if(!verify || !verify(sig,sizeof(sig),BR_HASH_OID_SHA256,32,&pub,signed_digest) ||
     memcmp(digest,signed_digest,32)){
    ota_last_reason="signature_invalid";goto finish;
  }
  // Verified exact binary; stage the command only now.
  picoOTA.begin();
  if(!picoOTA.addFile("firmware.bin")||!picoOTA.commit()){
    ota_last_reason="ota_commit";goto finish;
  }
  good=true;
 }
finish:
 if(!good){
  LittleFS.remove("firmware.bin");
  ota_reject_count++;
  ota_json(c,400,ota_last_reason);
 }else{
  ota_success_count++;
  ota_last_reason="staged";
  ota_json(c,200,nullptr);
  ota_restart_due=millis()+3000;
 }
 c.stop();
 polling_enabled=old_polling;
 ota_upload_busy=false;
 return true;
}
static void ota_get_status(EthernetClient& c){
 c.println("HTTP/1.1 200 OK");
 c.println("Content-Type: application/json; charset=utf-8");
 c.println("Cache-Control: no-store");
 c.println("Connection: close");c.println();
 c.print("{\"ota_supported\":true,\"mode\":\"signed_rsa2048_pkcs1_sha256\",\"state\":\"");
 c.print(ota_last_reason);c.print("\",\"accepted\":");c.print(ota_success_count);
 c.print(",\"rejected\":");c.print(ota_reject_count);
 c.print(",\"max_image_bytes\":");c.print(OTA_UPLOAD_MAX);
 c.println(",\"requires_usb_recovery_test\":true}");
 c.flush();c.stop();
}
#endif
