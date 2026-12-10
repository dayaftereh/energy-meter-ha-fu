#include "meter_profiles.h"
#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>
#include "mdns_advertiser.h"
#include <EEPROM.h>
#include <hardware/flash.h>
#include <hardware/sync.h>
#include <stddef.h>
#include <hardware/flash.h>
#include <hardware/sync.h>
#include <hardware/uart.h>
#include <hardware/regs/uart.h>
#include <hardware/structs/uart.h>
#include <hardware/clocks.h>
#include <pico/unique_id.h>
#include <pico/bootrom.h>
#include <pico/rand.h>
#include <ctype.h>

// Derived from RC0.6.58 U1/U7/U5/U6 nets, NOT the other Energy Meter project.
static constexpr uint8_t MISO_PIN=4, CS_PIN=5, SCLK_PIN=6, MOSI_PIN=7;
static constexpr uint8_t TX_PIN=8, RX_PIN=9, DIR_PIN=10, LED_N=19, INT_N=20, RST_N=21, VBUS_PIN=24;
static constexpr uint32_t RTU_BAUD=9600;
static constexpr uint16_t TCP_PORT=80;

#if defined(ENERGY_METER_OTA_LAB)
static const char* marker="EM-HA-FU-1.3.13-ota";
#else
static const char* marker="EM-HA-FU-1.2.3";
#endif
static constexpr uint8_t SLAVE_UNIT=2;
static constexpr uint32_t SLAVE_RESPONSE_DELAY_MS=1000;
static constexpr uint32_t MASTER_TIMEOUT_MS=800;
enum class Role: uint8_t { LISTEN, MASTER, SLAVE };
static Role current_role=Role::LISTEN; // Safe at boot; never drives bus without explicit operator selection.
static const char* role_name(){return current_role==Role::MASTER?"MASTER":current_role==Role::SLAVE?"SLAVE":"LISTEN";}
static uint8_t mac[6], jedec[4]; static pico_unique_board_id_t uid;
static bool ram_ok=false, spi_ok=false, uart_ok=false, crc_ok=false, net_ok=false, net_attempted=false;
static uint8_t versionr=0, phy=0;
static uint32_t valid_rtu=0, invalid_rtu=0, rx_bytes=0, last_status=0, last_link=0, last_net_attempt=0;
static uint32_t phy_link_up_samples=0, phy_link_down_samples=0, phy_flaps=0, dhcp_attempts=0;
static uint8_t phy_last_link=2, phy_consecutive_up=0, phy_consecutive_down=0;
struct NetworkSettings {
  uint8_t mode=0; // 0=DHCP,1=static
  uint8_t ip[4]={0};
  uint8_t mask[4]={0};
  uint8_t gateway[4]={0};
  uint8_t dns[4]={0};
};
static NetworkSettings net_settings;
static uint32_t net_apply_at=0;
static char mac_text[18]={0};
static IPAddress addr(const uint8_t a[4]){return IPAddress(a[0],a[1],a[2],a[3]);}
static void net_mac_string(){
  snprintf(mac_text,sizeof(mac_text),"%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
}
static uint8_t slave_reply[96];
static size_t slave_reply_len=0;
static uint32_t slave_due_ms=0;
static bool slave_pending=false;
static uint32_t slave_rx_count=0, slave_tx_count=0, slave_ignored_count=0;

// Active-low ERROR LED D26 / GPIO19. Monotonic patterns:
// healthy: 100ms pulse every 3s; DHCP/link warning: double pulse every 2s;
// recent RTU errors: triple pulse every 2s; sustained RTU loss: rapid flash.
static uint32_t rtu_last_good_ms=0,rtu_last_fail_ms=0,rtu_good_count=0;
static bool led_on=false;
static const char* led_mode_name(){
  if(millis()>60000 && !rtu_good_count && current_role==Role::MASTER)return "RTU_NO_DATA";
  if(rtu_last_fail_ms && uint32_t(millis()-rtu_last_fail_ms)<30000)return "RTU_ERRORS";
  if(millis()>15000 && !net_ok)return "NETWORK";
  return "HEALTHY";
}
static void led_tick(){
  const char* mode=led_mode_name();
  uint32_t now=millis(),tick=now%3000u;
  bool state=false;
  if(!strcmp(mode,"RTU_NO_DATA"))state=(now%400u)<200u;
  else if(!strcmp(mode,"RTU_ERRORS")){tick=now%2000u;state=tick<110||(tick>=300&&tick<410)||(tick>=600&&tick<710);}
  else if(!strcmp(mode,"NETWORK")){tick=now%2000u;state=tick<110||(tick>=300&&tick<410);}
  else state=tick<100u;
  if(led_on!=state){led_on=state;digitalWrite(LED_N,state?LOW:HIGH);}
}
static EthernetServer server(TCP_PORT);
static EnergyMdns mdns;
static uint8_t frame[256]; static uint16_t frame_len=0; static uint32_t frame_last=0;
static char line[96]; static size_t line_len=0;
static uint16_t crc16(const uint8_t* p,size_t n) {
  uint16_t c=0xffff; while(n--){c^=*p++; for(unsigned j=0;j<8;j++)c=(c&1)?(c>>1)^0xa001:c>>1;} return c;
}
static void hexbytes(const uint8_t* a,size_t n) {
  for(size_t i=0;i<n;i++){if(a[i]<16)Serial.print('0');Serial.print(a[i],HEX);}
}
static void wread(uint16_t addr,uint8_t* out,size_t n,uint32_t hz=1000000) {
  SPI.beginTransaction(SPISettings(hz,MSBFIRST,SPI_MODE0)); digitalWrite(CS_PIN,LOW);
  SPI.transfer(addr>>8); SPI.transfer(addr&255); SPI.transfer(0);
  for(size_t i=0;i<n;i++)out[i]=SPI.transfer(0);
  digitalWrite(CS_PIN,HIGH);SPI.endTransaction();
}
static void wwrite(uint16_t addr,const uint8_t* in,size_t n) {
  SPI.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE0));digitalWrite(CS_PIN,LOW);
  SPI.transfer(addr>>8);SPI.transfer(addr&255);SPI.transfer(4);
  for(size_t i=0;i<n;i++)SPI.transfer(in[i]);
  digitalWrite(CS_PIN,HIGH);SPI.endTransaction();
}
static uint8_t wreg(uint16_t addr,uint32_t hz=1000000){uint8_t b=0;wread(addr,&b,1,hz);return b;}
static bool wtest() {
  versionr=wreg(0x0039); if(versionr!=4)return false;
  for(unsigned i=0;i<16;i++)if(wreg(0x0039,1000000)!=4 || wreg(0x0039,8000000)!=4)return false;
  // Scratch test of MAC register, before starting network, restore immediately.
  uint8_t old[6], readback[6], pattern[6]={2,0xa5,0x5a,0x33,0xcc,0x19};
  wread(0x0009,old,6);wwrite(0x0009,pattern,6);wread(0x0009,readback,6);
  bool ok=!memcmp(pattern,readback,6);wwrite(0x0009,old,6);wread(0x0009,readback,6);
  return ok&&!memcmp(old,readback,6);
}
static bool ramtest(){
  volatile uint32_t sample[256];
  for(unsigned i=0;i<256;i++)sample[i]=0x5aa5a55aU^(i*0x01010101U);
  for(unsigned i=0;i<256;i++)if(sample[i]!=(0x5aa5a55aU^(i*0x01010101U)))return false;
  return true;
}
static void flash_id(){
  uint8_t tx[4]={0x9f,0,0,0};uint32_t ints=save_and_disable_interrupts();
  flash_do_cmd(tx,jedec,4);restore_interrupts(ints);
}
static bool uarttest() {
  // Internal PL011 loopback. RS485 driver is disabled at GPIO10 throughout.
  digitalWrite(DIR_PIN,LOW);
  while(uart_is_readable(uart1))uart_getc(uart1);
  hw_set_bits(&uart_get_hw(uart1)->cr,UART_UARTCR_LBE_BITS);
  const uint8_t test[]={0x55,0xaa,0x00,0xff,0x19};
  uart_write_blocking(uart1,test,sizeof(test));uart_tx_wait_blocking(uart1);
  bool ok=true;
  for(uint8_t v:test){uint32_t t=millis();while(!uart_is_readable(uart1)&&millis()-t<100)delay(1);
    if(!uart_is_readable(uart1)||uint8_t(uart_getc(uart1))!=v){ok=false;break;}}
  hw_clear_bits(&uart_get_hw(uart1)->cr,UART_UARTCR_LBE_BITS);
  while(uart_is_readable(uart1))uart_getc(uart1);
  return ok;
}
static void status() {
  if(spi_ok)phy=wreg(0x002e);
  Serial.print("STATUS ");Serial.print(marker);
  Serial.print(" ROLE=");Serial.print(role_name());
  Serial.print(" CPU_HZ=");Serial.print(clock_get_hz(clk_sys));
  Serial.print(" RAM=");Serial.print(ram_ok?"PASS":"FAIL");
  Serial.print(" UID=");hexbytes(uid.id,8);
  Serial.print(" JEDEC=");hexbytes(jedec+1,3);
  Serial.print(" FLASH=");Serial.print((jedec[1]==0xef&&jedec[2]==0x40&&jedec[3]==0x18)?"PASS_16MB":"CHECK");
  Serial.print(" VBUS=");Serial.print(digitalRead(VBUS_PIN));
  Serial.print(" W5500_VER=0x");Serial.print(versionr,HEX);
  Serial.print(" SPI=");Serial.print(spi_ok?"PASS":"FAIL");
  Serial.print(" PHY=0x");Serial.print(phy,HEX);
  Serial.print(" LINK=");Serial.print(spi_ok&&(phy&1)?"UP":"DOWN_OR_UNKNOWN");
  Serial.print(" SPEED=");Serial.print(phy&2?"100":"10");
  Serial.print(" DUPLEX=");Serial.print(phy&4?"FULL":"HALF");
  Serial.print(" NET_MODE=");Serial.print(net_settings.mode?"STATIC":"DHCP");
  Serial.print(" MAC=");Serial.print(mac_text);
  Serial.print(" DHCP=");Serial.print(net_ok?"PASS":net_attempted?"NO_LEASE":"PENDING");
  Serial.print(" LINK_UP_SAMPLES=");Serial.print(phy_link_up_samples);
  Serial.print(" LINK_DOWN_SAMPLES=");Serial.print(phy_link_down_samples);
  Serial.print(" LINK_FLAPS=");Serial.print(phy_flaps);
  Serial.print(" DHCP_ATTEMPTS=");Serial.print(dhcp_attempts);
  if(net_ok){Serial.print(" IP=");Serial.print(Ethernet.localIP());Serial.print(" MASK=");Serial.print(Ethernet.subnetMask());}
  Serial.print(" UART1_INTERNAL=");Serial.print(uart_ok?"PASS":"FAIL");
  Serial.print(" MODBUS_CRC=");Serial.print(crc_ok?"PASS":"FAIL");
  Serial.print(" LED_MODE=");Serial.print(led_mode_name());
  Serial.print(" LED_D26_STATE=");Serial.print(led_on?"ON":"OFF");
  if(current_role==Role::SLAVE){
    Serial.print(" UNIT=");Serial.print(SLAVE_UNIT);
    Serial.print(" REPLY_DELAY_MS=");Serial.print(SLAVE_RESPONSE_DELAY_MS);
    Serial.print(" SLAVE_RX=");Serial.print(slave_rx_count);
    Serial.print(" SLAVE_TX=");Serial.print(slave_tx_count);
    Serial.print(" SLAVE_IGNORED=");Serial.print(slave_ignored_count);
    Serial.print(" SLAVE_PENDING=");Serial.print(slave_pending?1:0);
  }else if(current_role==Role::MASTER){
    Serial.print(" MASTER_TIMEOUT_MS=");Serial.print(MASTER_TIMEOUT_MS);
  }
  Serial.print(" RS485_DIR=");Serial.print(digitalRead(DIR_PIN));
  Serial.print(" RX_BYTES=");Serial.print(rx_bytes);
  Serial.print(" RTU_VALID=");Serial.print(valid_rtu);
  Serial.print(" RTU_BAD=");Serial.println(invalid_rtu);
}
static void network() {
  if(!spi_ok){Serial.println("NET SKIP SPI_FAIL");return;}
  phy=wreg(0x002e);if(!(phy&1)){Serial.println("NET SKIP LINK_DOWN");return;}
  Serial.print("NET START MODE=");Serial.print(net_settings.mode?"STATIC":"DHCP");
  Serial.print(" MAC=");Serial.println(mac_text);
  net_attempted=true;last_net_attempt=millis();dhcp_attempts++;
  Ethernet.init(CS_PIN);
  if(net_settings.mode){
    Ethernet.begin(mac,addr(net_settings.ip),addr(net_settings.dns),
                   addr(net_settings.gateway),addr(net_settings.mask));
    net_ok=true;
  }else{
    net_ok=Ethernet.begin(mac,2200,800)==1;
  }
  if(net_ok){server.begin();mdns.stop();bool mdns_ok=mdns.begin(mac_text,Ethernet.localIP());Serial.print("MDNS ");Serial.println(mdns_ok?"READY":"UNAVAILABLE");Serial.print("NET PASS IP=");Serial.print(Ethernet.localIP());Serial.print(" TCP_PORT=");Serial.println(TCP_PORT);}
  else Serial.println("NET DHCP NO_LEASE");
}
static void rs485_send(const uint8_t* data,size_t n){
  // GPIO10 drives U5 DE and /RE together. Always return to receive mode.
  digitalWrite(DIR_PIN,HIGH);
  delayMicroseconds(80);
  uart_write_blocking(uart1,data,n);
  uart_tx_wait_blocking(uart1);
  delayMicroseconds(110);
  digitalWrite(DIR_PIN,LOW);
}
static bool crc_valid(const uint8_t* p,size_t n){
  return n>=4 && crc16(p,n-2)==(uint16_t(p[n-2])|(uint16_t(p[n-1])<<8));
}
static void append_crc(uint8_t* p,size_t len_without_crc){
  uint16_t c=crc16(p,len_without_crc);
  p[len_without_crc]=uint8_t(c);
  p[len_without_crc+1]=uint8_t(c>>8);
}
// Diagnostic metrics for read-only Modbus transactions (USB dump on demand).
struct RtuDiag {
  uint32_t ok=0, timeout=0, crc_error=0, invalid_frame=0, exception=0;
  uint32_t late_first_byte=0;
  uint32_t latency_sum_us=0, latency_max_us=0, latency_min_us=0xFFFFFFFFu;
  uint32_t rx_bytes=0, samples=0;
};
static RtuDiag rtu_diag[4];
static uint32_t rx_first_us=0;
static uint32_t rx_last_us=0;
static bool rtu_trace=false;
static void diag_print(){
  Serial.print("DIAG trace=");Serial.println(rtu_trace?1:0);
  for(unsigned i=0;i<4;i++){
    const RtuDiag& d=rtu_diag[i];
    Serial.print("DIAG id=");Serial.print(i+1);
    Serial.print(" ok=");Serial.print(d.ok);
    Serial.print(" timeout=");Serial.print(d.timeout);
    Serial.print(" crc_error=");Serial.print(d.crc_error);
    Serial.print(" invalid=");Serial.print(d.invalid_frame);
    Serial.print(" exception=");Serial.print(d.exception);
    Serial.print(" rx_bytes=");Serial.print(d.rx_bytes);
    Serial.print(" latency_avg_us=");Serial.print(d.samples?d.latency_sum_us/d.samples:0);
    Serial.print(" latency_min_us=");Serial.print(d.samples?d.latency_min_us:0);
    Serial.print(" latency_max_us=");Serial.println(d.latency_max_us);
  }
}
static void wait_receive(uint8_t* out,size_t cap,size_t& n,uint32_t timeout_ms){
  n=0;rx_first_us=0;rx_last_us=0;uint32_t t=millis();uint32_t last=micros();
  while(uint32_t(millis()-t)<timeout_ms){
    while(uart_is_readable(uart1)){
      uint8_t v=uart_getc(uart1);rx_bytes++;if(!rx_first_us)rx_first_us=micros();rx_last_us=micros();
      if(n<cap)out[n++]=v;else { n=cap; }
      last=micros();
    }
    if(n && uint32_t(micros()-last)>4500)break;
    led_tick();
    delayMicroseconds(150);
  }
}
static bool master_request(const uint8_t* request,size_t request_len,bool echo_mode,unsigned reg_count,const meters::Field* field=nullptr,double* measured=nullptr,bool quiet=false,uint8_t* register_bytes=nullptr){
  if(request_len>80 || request_len<4){Serial.println("RTU INVALID_ARGS");return false;}
  while(uart_is_readable(uart1))uart_getc(uart1);
  frame_len=0;delay(6);
  if(!quiet){Serial.print("RTU_TX ");hexbytes(request,request_len);Serial.println();}
  rs485_send(request,request_len);
  const uint32_t tx_done_us=micros();
  uint8_t response[96];size_t response_len=0;
  wait_receive(response,sizeof(response),response_len,MASTER_TIMEOUT_MS);
  bool ok=crc_valid(response,response_len);
  bool exact=ok&&echo_mode&&response_len==request_len&&!memcmp(response,request,response_len);
  bool standard=ok&&!echo_mode&&response_len==size_t(5+2*reg_count)&&response[0]==request[0]&&response[1]==request[1]&&response[2]==2*reg_count;
  bool exception=ok&&!echo_mode&&response_len==5&&response[0]==request[0]&&response[1]==(request[1]|0x80);
  if(request[0]>=1 && request[0]<=4){
    RtuDiag& d=rtu_diag[request[0]-1];
    d.rx_bytes+=response_len;
    uint32_t latency=rx_first_us?uint32_t(rx_first_us-tx_done_us):0;
    if(standard||exact){
      d.ok++;d.samples++;
      // Keep total bounded in prolonged operation (use mean of bounded subset).
      if(d.samples>4000){d.samples=1;d.latency_sum_us=latency;}
      else d.latency_sum_us+=latency;
      if(latency<d.latency_min_us)d.latency_min_us=latency;
      if(latency>d.latency_max_us)d.latency_max_us=latency;
    }else if(exception)d.exception++;
    else if(!response_len)d.timeout++;
    else if(!ok)d.crc_error++;
    else d.invalid_frame++;
    if(rtu_trace){
      Serial.print("RTU_DIAG id=");Serial.print(request[0]);
      Serial.print(" fc=");Serial.print(request[1]);
      Serial.print(" addr=");Serial.print((uint16_t(request[2])<<8)|request[3]);
      Serial.print(" words=");Serial.print(reg_count);
      Serial.print(" result=");Serial.print(standard||exact?"ok":exception?"exception":!response_len?"timeout":!ok?"crc":"invalid");
      Serial.print(" bytes=");Serial.print(response_len);
      Serial.print(" first_us=");Serial.print(latency);
      Serial.print(" duration_us=");Serial.println(uint32_t(micros()-tx_done_us));
    }
  }

  if(!quiet){
  Serial.print("RTU_RESULT ");Serial.print(exact?"PASS_ECHO":standard?(request[1]==4?"PASS_FC04":"PASS_FC03"):exception?"EXCEPTION_VALID":response_len?"BAD_RESPONSE":"TIMEOUT");
  Serial.print(" CRC=");Serial.print(ok?"PASS":"FAIL");
  Serial.print(" DATA=");hexbytes(response,response_len);Serial.println();
  }
  if(standard && register_bytes && reg_count<=16)memcpy(register_bytes,response+3,reg_count*2);
  if(standard && field){
    double value=meters::decode(*field,response+3);
    if(measured) *measured=value;
    if(!quiet){Serial.print("METER_VALUE ");Serial.print(request[0]);Serial.print(" ");Serial.print(field->name);Serial.print("=");Serial.println(value,3);}
  }
  return standard||exact;
}
static void rtu_read(unsigned id,unsigned addr,unsigned count,unsigned fc=3,const meters::Field* field=nullptr) {
  if(current_role!=Role::MASTER){Serial.println("ERR ROLE_NOT_MASTER");return;}
  if((fc!=3&&fc!=4)||id<1||id>247||addr>65535||count<1||count>16||addr+count>65536){Serial.println("RTU INVALID_ARGS");return;}
  uint8_t q[8]={uint8_t(id),uint8_t(fc),uint8_t(addr>>8),uint8_t(addr),uint8_t(count>>8),uint8_t(count),0,0};
  append_crc(q,6);
  master_request(q,sizeof(q),false,count,field);
}

// G2 cooperative read-only scheduler: bounded one RTU transaction per loop.
// No flash writes, no web-client-induced RTU queries, no invalid zero substitution.
struct Reading {
  double value=0;
  uint32_t last_ok_ms=0;
  uint32_t next_due_ms=0;
  uint32_t ok_count=0;
  uint32_t error_count=0;
  bool valid=false;
};
// Devices occupy stable slots. slave_id == 0 means vacant (not polled).
static constexpr unsigned CONFIG_SLOTS=32;
struct DeviceCache {
  uint8_t id=0;
  bool ws100=true;
  char name[40]={0};
  Reading readings[9];
  uint32_t failures=0;
  uint32_t successes=0;
  uint32_t consecutive_failures=0;
  uint32_t offline_until_ms=0;
};
static DeviceCache devices[CONFIG_SLOTS]={{1,true,"WS100-1"},{2,true,"WS100-2"},{3,false,"DAC-3"},{4,false,"DAC-4"}};
static bool polling_enabled=false;
static uint32_t next_poll_at=0;
static unsigned scheduler_cursor=0;
static constexpr uint32_t RTU_MIN_REQUEST_GAP_MS=150;

// Migrate the four-device schema v1 in-place, preserving revision and names.
// v2 fits in a single 4096-byte emulated EEPROM sector, with CRC32.
// This sector is NOT power-cut atomic; do not claim dual-bank guarantees.
static constexpr uint32_t CONFIG_MAGIC=0x46554148u;
static constexpr uint16_t CONFIG_SCHEMA=3;
struct SavedDevice {uint8_t slave;uint8_t type;char name[40];};
struct SavedConfig {
  uint32_t magic;
  uint16_t schema;
  uint16_t count;
  uint32_t revision;
  SavedDevice entries[CONFIG_SLOTS];
  NetworkSettings network;
  uint32_t crc32;
};
struct SavedConfigV2 {
  uint32_t magic;uint16_t schema;uint16_t count;uint32_t revision;
  SavedDevice entries[CONFIG_SLOTS];
  uint32_t crc32;
};
struct SavedLegacyConfig {
  uint32_t magic;uint16_t schema;uint16_t count;uint32_t revision;
  SavedDevice entries[4];
  uint32_t crc32;
};
static_assert(sizeof(SavedConfig)<4096,"EEPROM capacity exceeded");
static uint32_t config_revision=0;
static bool config_dirty=false;
static uint32_t cfg_crc(const uint8_t* data,size_t n){
  uint32_t crc=0xFFFFFFFFu;
  for(size_t i=0;i<n;i++){crc^=data[i];for(int j=0;j<8;j++)crc=(crc>>1)^(crc&1?0xEDB88320u:0);}
  return ~crc;
}
static bool saved_entries_valid(const SavedDevice* a,unsigned n){
  for(unsigned i=0;i<n;i++){
    uint8_t id=a[i].slave;
    if(a[i].type>1 || !memchr(a[i].name,0,sizeof(a[i].name)))return false;
    if(id==0)continue;
    if(id>247 || !a[i].name[0])return false;
    for(unsigned j=0;j<i;j++)if(a[j].slave==id)return false;
  }
  return true;
}
static bool config_valid(const SavedConfig& c){
  return c.magic==CONFIG_MAGIC && c.schema==CONFIG_SCHEMA && c.count==CONFIG_SLOTS &&
         cfg_crc(reinterpret_cast<const uint8_t*>(&c),offsetof(SavedConfig,crc32))==c.crc32 &&
         saved_entries_valid(c.entries,CONFIG_SLOTS);
}
static bool config_v2_valid(const SavedConfigV2& c){
  return c.magic==CONFIG_MAGIC && c.schema==2 && c.count==CONFIG_SLOTS &&
         cfg_crc(reinterpret_cast<const uint8_t*>(&c),offsetof(SavedConfigV2,crc32))==c.crc32 &&
         saved_entries_valid(c.entries,CONFIG_SLOTS);
}
static bool legacy_valid(const SavedLegacyConfig& c){
  return c.magic==CONFIG_MAGIC && c.schema==1 && c.count==4 &&
         cfg_crc(reinterpret_cast<const uint8_t*>(&c),offsetof(SavedLegacyConfig,crc32))==c.crc32 &&
         saved_entries_valid(c.entries,4);
}
// Two dedicated, independently erasable 4-KiB sectors adjacent to EEPROM.
// Bank 0 is the sector preceding the legacy EEPROM sector, bank 1 occupies
// the existing legacy EEPROM sector. The legacy sector stays untouched until
// the new bank has been fully written, verified and committed.
//
// The final 256B page of each sector is a commit marker written LAST.
// A torn write or power loss before this marker remains invisible on boot.
// RP2040 can execute no flash/XIP code while flash erase/program is active;
// use the same safe IRQ/core sequencing as Arduino-Pico EEPROMClass.
extern "C" uint8_t _EEPROM_start;
static constexpr uint32_t CONFIG_SECTOR_SIZE=4096;
static constexpr uint32_t CONFIG_PAGE_SIZE=256;
static constexpr uint32_t CONFIG_COMMIT_OFFSET=CONFIG_SECTOR_SIZE-CONFIG_PAGE_SIZE;
static constexpr uint32_t CONFIG_MARKER=0x9E72AB36u;
struct BankMarker {
  uint32_t magic;
  uint32_t revision;
  uint32_t config_crc;
  uint32_t check;
};
static_assert(sizeof(SavedConfig)<CONFIG_COMMIT_OFFSET,"Config must fit bank data area");
static_assert(sizeof(BankMarker)<=CONFIG_PAGE_SIZE,"Commit marker must fit final page");
static int config_active_bank=-1; // -1 = schema1/2 legacy or defaults
static uint32_t config_sector_offset(unsigned bank){
#if defined(ENERGY_METER_OTA_LAB)
  // The OTA-lab linker excludes the final 8KiB from LittleFS.
  // Keep the existing A/B physical bank addresses unchanged.
  return 0x00FFE000u+(bank*CONFIG_SECTOR_SIZE);
#else
  uintptr_t legacy=reinterpret_cast<uintptr_t>(&_EEPROM_start)-XIP_BASE;
  return static_cast<uint32_t>(legacy-(bank==0?CONFIG_SECTOR_SIZE:0));
#endif
}
static const uint8_t* config_sector(unsigned bank){
  return reinterpret_cast<const uint8_t*>(XIP_BASE+0x00FFE000u+(bank*CONFIG_SECTOR_SIZE));
}
static bool config_bank_valid(unsigned bank,SavedConfig* out=nullptr){
  const uint8_t* sector=config_sector(bank);
  SavedConfig c={};
  memcpy(&c,sector,sizeof(c));
  BankMarker mark={};
  memcpy(&mark,sector+CONFIG_COMMIT_OFFSET,sizeof(mark));
  if(!config_valid(c)||mark.magic!=CONFIG_MARKER||mark.revision!=c.revision ||
     mark.config_crc!=c.crc32||
     mark.check!=(CONFIG_MARKER^mark.revision^mark.config_crc^0xA56C12D4u))return false;
  if(out)*out=c;
  return true;
}
static bool config_v2_bank_valid(unsigned bank,SavedConfigV2* out=nullptr){
  const uint8_t* sector=config_sector(bank);
  SavedConfigV2 old={};BankMarker mark={};
  memcpy(&old,sector,sizeof(old));memcpy(&mark,sector+CONFIG_COMMIT_OFFSET,sizeof(mark));
  if(!config_v2_valid(old)||mark.magic!=CONFIG_MARKER||mark.revision!=old.revision ||
     mark.config_crc!=old.crc32 ||
     mark.check!=(CONFIG_MARKER^mark.revision^mark.config_crc^0xA56C12D4u))return false;
  if(out)*out=old;
  return true;
}
static void config_apply_v2(const SavedConfigV2& c){
  for(unsigned i=0;i<CONFIG_SLOTS;i++){
    devices[i].id=c.entries[i].slave;devices[i].ws100=c.entries[i].type==0;
    memcpy(devices[i].name,c.entries[i].name,sizeof(devices[i].name));
    for(auto& reading:devices[i].readings)reading=Reading();
  }
  net_settings=NetworkSettings();
  config_revision=c.revision;config_dirty=true; // migrate on next save
}
static void config_apply(const SavedConfig& c){
  for(unsigned i=0;i<CONFIG_SLOTS;i++){
    devices[i].id=c.entries[i].slave;
    devices[i].ws100=c.entries[i].type==0;
    memcpy(devices[i].name,c.entries[i].name,sizeof(devices[i].name));
    for(auto& reading:devices[i].readings)reading=Reading();
    devices[i].successes=devices[i].failures=0;
  }
  net_settings=c.network;
  config_revision=c.revision;config_dirty=false;
}
static void config_storage_status(){
  SavedConfig a={},b={};
  bool valid_a=config_bank_valid(0,&a),valid_b=config_bank_valid(1,&b);
  Serial.print("CFG_AB active=");Serial.print(config_active_bank);
  Serial.print(" bank0=");Serial.print(valid_a?"VALID":"INVALID");
  Serial.print(" rev0=");Serial.print(valid_a?a.revision:0);
  Serial.print(" bank1=");Serial.print(valid_b?"VALID":"INVALID");
  Serial.print(" rev1=");Serial.print(valid_b?b.revision:0);
  Serial.print(" running_revision=");Serial.println(config_revision);
}
static void config_load(){
  // Check size/alignment before touching any flash: only the two final sectors
  // are used. Linker places _EEPROM_start at 0x10fff000 for the 16-MiB target.
  uintptr_t offset=reinterpret_cast<uintptr_t>(&_EEPROM_start)-XIP_BASE;
#if defined(ENERGY_METER_OTA_LAB)
  // In the lab linker _EEPROM_start is the boundary BEFORE our own two sectors.
  // EEPROM must never be used on this firmware; only custom A/B flash writes.
  if(offset!=0x00FFD000u){Serial.println("CFG_FLASH_LAYOUT_UNEXPECTED");return;}
#else
  if(offset!=0x00FFF000u){Serial.println("CFG_FLASH_LAYOUT_UNEXPECTED");return;}
#endif
  SavedConfig a={},b={};
  bool va=config_bank_valid(0,&a),vb=config_bank_valid(1,&b);
  if(va||vb){
    config_active_bank=!va?1:!vb?0:int32_t(b.revision-a.revision)>0?1:0;
    config_apply(config_active_bank==0?a:b);
    Serial.print("CFG A/B LOADED bank=");Serial.print(config_active_bank);
    Serial.print(" rev=");Serial.println(config_revision);
    return;
  }
  // Preserve the last committed V2 configuration when upgrading firmware.
  SavedConfigV2 v2a={},v2b={};
  bool olda=config_v2_bank_valid(0,&v2a),oldb=config_v2_bank_valid(1,&v2b);
  if(olda||oldb){
    config_active_bank=!olda?1:!oldb?0:int32_t(v2b.revision-v2a.revision)>0?1:0;
    config_apply_v2(config_active_bank==0?v2a:v2b);
    Serial.print("CFG V2 BANK MIGRATE rev=");Serial.println(config_revision);
    return;
  }
  // Existing on-device four/32-slot EEPROM-format sector remains readable
  // without EEPROM.begin() because the sector is memory mapped in XIP.
  SavedConfigV2 c={};memcpy(&c,config_sector(1),sizeof(c));
  if(config_v2_valid(c)){
    config_apply_v2(c);config_active_bank=-1;
    Serial.print("CFG V2 LEGACY rev=");Serial.println(config_revision);
    return;
  }
  SavedLegacyConfig old={};memcpy(&old,config_sector(1),sizeof(old));
  if(legacy_valid(old)){
    for(unsigned i=0;i<4;i++){
      devices[i].id=old.entries[i].slave;
      devices[i].ws100=old.entries[i].type==0;
      memcpy(devices[i].name,old.entries[i].name,sizeof(devices[i].name));
    }
    config_revision=old.revision;config_dirty=true;config_active_bank=-1;
    Serial.print("CFG V1 LEGACY rev=");Serial.println(config_revision);
    return;
  }
  Serial.println("CFG DEFAULTS - no valid stored config");
}


static bool config_write_bank(unsigned bank,const SavedConfig& c){
  const uint32_t offset=config_sector_offset(bank);
  if(offset!=0x00FFE000u&&offset!=0x00FFF000u)return false;
  // Never erase the currently selected validated bank.
  if(static_cast<int>(bank)==config_active_bank)return false;
  alignas(4) uint8_t page[CONFIG_PAGE_SIZE];
  noInterrupts();
  rp2040.idleOtherCore();
  flash_range_erase(offset,CONFIG_SECTOR_SIZE);
  // Program payload first. The last marker page is left erased.
  const uint8_t* body=reinterpret_cast<const uint8_t*>(&c);
  for(unsigned pos=0;pos<sizeof(c);pos+=CONFIG_PAGE_SIZE){
    memset(page,0xff,sizeof(page));
    size_t take=sizeof(c)-pos;
    if(take>sizeof(page))take=sizeof(page);
    memcpy(page,body+pos,take);
    flash_range_program(offset+pos,page,sizeof(page));
  }
  rp2040.resumeOtherCore();
  interrupts();
  // Read back and validate payload BEFORE making bank committed.
  SavedConfig readback={};
  memcpy(&readback,config_sector(bank),sizeof(readback));
  if(!config_valid(readback)||memcmp(&readback,&c,sizeof(c))!=0)return false;
  BankMarker marker={CONFIG_MARKER,c.revision,c.crc32,
                     CONFIG_MARKER^c.revision^c.crc32^0xA56C12D4u};
  memset(page,0xff,sizeof(page));
  memcpy(page,&marker,sizeof(marker));
  noInterrupts();rp2040.idleOtherCore();
  flash_range_program(offset+CONFIG_COMMIT_OFFSET,page,sizeof(page));
  rp2040.resumeOtherCore();interrupts();
  return config_bank_valid(bank);
}
static unsigned active_device_count(){
  unsigned n=0;for(unsigned i=0;i<CONFIG_SLOTS;i++)if(devices[i].id)n++;
  return n;
}
static void config_list(){
  Serial.print("CFG revision=");Serial.print(config_revision);
  Serial.print(" active=");Serial.print(active_device_count());
  Serial.print(" max=");Serial.print(CONFIG_SLOTS);
  Serial.print(" dirty=");Serial.println(config_dirty?1:0);
  for(unsigned i=0;i<CONFIG_SLOTS;i++)if(devices[i].id){
    Serial.print("CFG slot=");Serial.print(i+1);
    Serial.print(" slave=");Serial.print(devices[i].id);
    Serial.print(" type=");Serial.print(devices[i].ws100?"ws":"dac");
    Serial.print(" name=");Serial.println(devices[i].name);
  }
}
static bool config_save(){
  if(polling_enabled){Serial.println("ERR CFG_STOP_POLL_FIRST");return false;}
  if(!config_dirty){Serial.println("CFG UNCHANGED");return true;}
  SavedConfig c={};
  c.magic=CONFIG_MAGIC;c.schema=CONFIG_SCHEMA;c.count=CONFIG_SLOTS;c.revision=config_revision+1;
  for(unsigned i=0;i<CONFIG_SLOTS;i++){
    c.entries[i].slave=devices[i].id;
    c.entries[i].type=devices[i].ws100?0:1;
    memcpy(c.entries[i].name,devices[i].name,sizeof(c.entries[i].name));
  }
  c.network=net_settings;
  c.crc32=cfg_crc(reinterpret_cast<const uint8_t*>(&c),offsetof(SavedConfig,crc32));
  const unsigned target=config_active_bank==0?1:0;
  if(!config_write_bank(target,c)){
    Serial.println("ERR CFG_FLASH_SAVE_OR_VERIFY");
    return false;
  }
  config_active_bank=target;config_revision=c.revision;config_dirty=false;
  Serial.print("CFG SAVED_AB bank=");Serial.print(target);
  Serial.print(" rev=");Serial.println(config_revision);
  return true;
}
static void config_set(char* input){
  if(polling_enabled){Serial.println("ERR CFG_STOP_POLL_FIRST");return;}
  unsigned slot=0,slave=0;char type[8]={0},name[40]={0};
  if(sscanf(input,"cfg set %u %u %7s %39[^\r\n]",&slot,&slave,type,name)!=4 ||
     slot<1||slot>CONFIG_SLOTS||slave<1||slave>247){
    Serial.println("ERR CFG_USAGE cfg set <slot1..32> <slave1..247> <ws|dac> <name>");return;
  }
  bool ws=strcmp(type,"ws")==0;
  if(!ws&&strcmp(type,"dac")){Serial.println("ERR CFG_TYPE");return;}
  size_t len=strlen(name);
  if(!len||len>=40){Serial.println("ERR CFG_NAME_LEN");return;}
  for(unsigned i=0;i<CONFIG_SLOTS;i++)if(i!=slot-1&&devices[i].id==slave){Serial.println("ERR CFG_DUPLICATE_SLAVE");return;}
  DeviceCache& dev=devices[slot-1];
  if(dev.id!=slave||dev.ws100!=ws){for(auto& r:dev.readings)r=Reading();dev.failures=dev.successes=0;}
  dev.id=uint8_t(slave);dev.ws100=ws;
  memset(dev.name,0,sizeof(dev.name));memcpy(dev.name,name,len);
  config_dirty=true;Serial.println("CFG UPDATED RAM_ONLY");
}
static bool utf8_name_valid(const char* name){
  const unsigned char* p=(const unsigned char*)name;
  size_t len=strlen(name);
  if(!len || len>=sizeof(devices[0].name))return false;
  for(size_t i=0;i<len;){
    unsigned char c=p[i];
    if(c<0x20||c==0x7f||c=='<'||c=='>'||c=='&'||c=='"'||c=='\\')return false;
    if(c<0x80){i++;continue;}
    unsigned n=(c>=0xc2&&c<=0xdf)?2:(c>=0xe0&&c<=0xef)?3:(c>=0xf0&&c<=0xf4)?4:0;
    if(!n||i+n>len)return false;
    for(unsigned j=1;j<n;j++)if((p[i+j]&0xc0)!=0x80)return false;
    // disallow overlong, surrogates, > U+10FFFF.
    if(n==3 && ((c==0xe0&&p[i+1]<0xa0)||(c==0xed&&p[i+1]>=0xa0)))return false;
    if(n==4 && ((c==0xf0&&p[i+1]<0x90)||(c==0xf4&&p[i+1]>=0x90)))return false;
    i+=n;
  }
  return true;
}

// LAN-local configuration endpoint. No USB token, by user request. A custom
// header and same-Origin check in HTTP service mitigate browser CSRF, but
// **do not authenticate** other LAN users. Keep on a trusted LAN only.
static bool parse_ipv4(const char* text,uint8_t out[4]){
  if(!text||strlen(text)>15)return false;
  unsigned a[4]={0};char tail=0;
  if(sscanf(text,"%u.%u.%u.%u%c",&a[0],&a[1],&a[2],&a[3],&tail)!=4)return false;
  for(unsigned i=0;i<4;i++){if(a[i]>255)return false;out[i]=uint8_t(a[i]);}
  return true;
}
static bool valid_net_settings(const NetworkSettings& n){
  if(n.mode==0)return true;
  if(n.mode!=1 || !n.ip[0] || n.ip[0]>=224 ||
     !n.gateway[0] || !n.dns[0])return false;
  uint32_t mask=0;
  for(unsigned i=0;i<4;i++)mask=(mask<<8)|n.mask[i];
  if(!mask || mask==0xffffffffu || ((~mask)&((~mask)+1u))!=0)return false;
  for(unsigned i=0;i<4;i++)if((n.ip[i]&n.mask[i])!=(n.gateway[i]&n.mask[i]))return false;
  uint32_t host=0,inv=~mask;
  for(unsigned i=0;i<4;i++)host=(host<<8)|n.ip[i];
  if((host&inv)==0 || (host&inv)==inv)return false;
  return true;
}
static const char* web_update_network(char* body){
  NetworkSettings candidate={};
  if(strcmp(body,"dhcp")!=0){
    // static\nip\nmask\ngateway\ndns
    char* items[5]={body};
    for(unsigned i=1;i<5;i++){
      char* delim=strchr(items[i-1],'\n');if(!delim)return "format";
      *delim=0;items[i]=delim+1;
    }
    if(strcmp(items[0],"static") ||
       !parse_ipv4(items[1],candidate.ip) || !parse_ipv4(items[2],candidate.mask) ||
       !parse_ipv4(items[3],candidate.gateway) || !parse_ipv4(items[4],candidate.dns))
      return "address";
    candidate.mode=1;
    if(!valid_net_settings(candidate))return "network_invalid";
  }
  bool same=memcmp(&net_settings,&candidate,sizeof(candidate))==0;
  if(same&&!config_dirty)return nullptr;
  NetworkSettings previous=net_settings;
  bool dirty_before=config_dirty,was_polling=polling_enabled;
  polling_enabled=false;net_settings=candidate;config_dirty=true;
  bool saved=config_save();
  if(!saved){net_settings=previous;config_dirty=dirty_before;}
  polling_enabled=was_polling;
  if(!saved)return "flash";
  net_apply_at=millis()+2000; // allow HTTP response to finish before IP changes
  return nullptr;
}
static const char* web_update_config(char* body){
  char* action=body;
  char* cur=strchr(action,'\n');if(cur)*cur++=0;
  if(!cur)return "format";
  unsigned slot=CONFIG_SLOTS;
  unsigned id=0;bool ws=true;char* name=nullptr;
  if(!strcmp(action,"add")){
    for(slot=0;slot<CONFIG_SLOTS;slot++)if(!devices[slot].id)break;
    if(slot==CONFIG_SLOTS)return "full";
  }else if(!strcmp(action,"update")||!strcmp(action,"delete")){
    char* endline=strchr(cur,'\n');
    if(endline)*endline=0;
    char* end=nullptr;unsigned long v=strtoul(cur,&end,10);
    if(!end||*end||v<1||v>CONFIG_SLOTS)return "slot";
    slot=v-1;
    if(!devices[slot].id)return "not_found";
    if(!strcmp(action,"delete")){
      DeviceCache previous=devices[slot];
      bool old_dirty=config_dirty,was_polling=polling_enabled;
      polling_enabled=false;devices[slot]=DeviceCache();
      config_dirty=true;
      bool ok=config_save();
      if(!ok){devices[slot]=previous;config_dirty=old_dirty;}
      else {scheduler_cursor=0;next_poll_at=millis()+RTU_MIN_REQUEST_GAP_MS;}
      polling_enabled=was_polling;
      return ok?nullptr:"flash";
    }
    if(!endline)return "format";
    cur=endline+1;
  }else return "operation";
  // add: "add\n<slave>\n<type>\n<name>"
  // update: "update\n<slot>\n<slave>\n<type>\n<name>"
  char* sep=strchr(cur,'\n');if(!sep)return "format";*sep=0;
  char* end=nullptr;unsigned long n=strtoul(cur,&end,10);
  if(!end||*end||n<1||n>247)return "slave";
  id=(unsigned)n;
  cur=sep+1;sep=strchr(cur,'\n');if(!sep)return "format";*sep=0;
  if(!strcmp(cur,"ws"))ws=true;
  else if(!strcmp(cur,"dac"))ws=false;
  else return "type";
  name=sep+1;
  if(!utf8_name_valid(name))return "name";
  for(unsigned i=0;i<CONFIG_SLOTS;i++)if(i!=slot&&devices[i].id==id)return "duplicate";
  DeviceCache previous=devices[slot];
  bool old_dirty=config_dirty,was_polling=polling_enabled;
  polling_enabled=false;
  DeviceCache& dev=devices[slot];
  if(dev.id!=id||dev.ws100!=ws){
    for(auto& reading:dev.readings)reading=Reading();
    dev.successes=dev.failures=0;
  }
  dev.id=uint8_t(id);dev.ws100=ws;
  memset(dev.name,0,sizeof(dev.name));memcpy(dev.name,name,strlen(name));
  config_dirty=true;
  bool ok=config_save();
  if(!ok){dev=previous;config_dirty=old_dirty;}
  else {scheduler_cursor=0;next_poll_at=millis()+RTU_MIN_REQUEST_GAP_MS;}
  polling_enabled=was_polling;
  return ok?nullptr:"flash";
}
static constexpr meters::Field dac_candidates[9]={
  {"voltage_candidate_v",0x0000,2,1.0,meters::Kind::FLOAT32},
  {"current_candidate_a",0x0006,2,1.0,meters::Kind::FLOAT32},
  {"active_power_candidate_w",0x000C,2,1.0,meters::Kind::FLOAT32},
  {"reactive_power_candidate_var",0x0012,2,1.0,meters::Kind::FLOAT32},
  {"apparent_power_candidate_va",0x0018,2,1.0,meters::Kind::FLOAT32},
  {"power_factor_candidate",0x001E,2,1.0,meters::Kind::FLOAT32},
  {"frequency_candidate_hz",0x0030,2,1.0,meters::Kind::FLOAT32},
  {"energy_import_candidate_kwh",0x0500,2,1.0,meters::Kind::FLOAT32},
  {"energy_export_candidate_kwh",0x0502,2,1.0,meters::Kind::FLOAT32}
};
static constexpr unsigned DAC_FIELD_COUNT=sizeof(dac_candidates)/sizeof(dac_candidates[0]);

static uint32_t boot_poll_at=0;
static uint32_t poll_ok=0,poll_fail=0;
// Conservative default: every grouped register set is refreshed at most once
// per 10 s; a separate 150 ms minimum gap separates complete RTU requests.
// No browser/API query can trigger a read; no retry storm on missing slaves.
static constexpr uint32_t POLL_INTERVAL_MS=10000;
static uint32_t field_interval_ms(unsigned,bool){return POLL_INTERVAL_MS;}

static void print_measurements(){
  Serial.print("POLL enabled=");Serial.print(polling_enabled?1:0);
  Serial.print(" ok=");Serial.print(poll_ok);
  Serial.print(" failed=");Serial.println(poll_fail);
  for(unsigned d=0;d<CONFIG_SLOTS;d++){
    const DeviceCache& dev=devices[d];
    if(!dev.id)continue;
    unsigned count=dev.ws100?9:DAC_FIELD_COUNT;
    Serial.print("DEVICE id=");Serial.print(dev.id);
    Serial.print(" type=");Serial.print(dev.ws100?"ws100_1943":"dac1100_v2_candidate");
    Serial.print(" success=");Serial.print(dev.successes);
    Serial.print(" errors=");Serial.println(dev.failures);
    for(unsigned i=0;i<count;i++){
      const meters::Field& f=dev.ws100?meters::ws100[i]:dac_candidates[i];
      const Reading& v=dev.readings[i];
      Serial.print("VALUE id=");Serial.print(dev.id);
      Serial.print(" field=");Serial.print(f.name);
      Serial.print(" state=");
      if(!v.valid)Serial.print("unknown");
      else if(uint32_t(millis()-v.last_ok_ms)>2*field_interval_ms(i,dev.ws100))Serial.print("stale");
      else Serial.print("ok");
      Serial.print(" value=");
      if(v.valid)Serial.print(v.value,3);else Serial.print("null");
      Serial.print(" age_ms=");
      if(v.valid)Serial.print(uint32_t(millis()-v.last_ok_ms));else Serial.print(-1);
      Serial.print(" success=");Serial.print(v.ok_count);
      Serial.print(" errors=");Serial.println(v.error_count);
    }
  }
}

// G3/G4 early READ-ONLY HTTP proof-of-concept; dynamic meter configuration,
// WebSocket, authentication and persistent flash settings are NOT yet exposed.
// No write endpoints. Browser reads the same cache as the USB measurements command.
static void http_headers(EthernetClient& c,const char* mime,int code=200){
  c.print("HTTP/1.1 ");c.println(code==200?"200 OK":code==404?"404 Not Found":"405 Method Not Allowed");
  c.print("Content-Type: ");c.println(mime);
  c.println("Connection: close");
  c.println("Cache-Control: no-store");
  c.println("X-Content-Type-Options: nosniff");
  c.println();
}
static const char* json_status(const Reading& v,unsigned f,bool ws){
  if(!v.valid)return "unknown";
  return uint32_t(millis()-v.last_ok_ms)>2*field_interval_ms(f,ws)?"stale":"ok";
}
static void json_devices_array(EthernetClient& c){
  c.print("[");bool first=true;
  for(unsigned d=0;d<CONFIG_SLOTS;d++){
    const DeviceCache& dev=devices[d];if(!dev.id)continue;
    if(!first)c.print(',');
    first=false;
    c.print("{\"device_id\":\"m");c.print(d+1);
    c.print("\",\"slot\":");c.print(d+1);
    c.print(",\"slave_id\":");c.print(dev.id);
    c.print(",\"name\":\"");c.print(dev.name);
    c.print("\",\"driver_type\":\"");c.print(dev.ws100?"ws100_1943":"dac1100_v2_candidate");
    c.print("\",\"enabled\":true}");
    c.flush(); // keep each device below W5500 TX FIFO size
  }
  c.print("]");
}
static void json_devices(EthernetClient& c){
  c.print("{\"api_version\":1,\"devices\":");
  json_devices_array(c);
  c.println("}");
}
static void json_measurements(EthernetClient& c){
  c.print("{\"api_version\":1,\"uptime_ms\":");c.print(millis());
  c.print(",\"polling\":");c.print(polling_enabled?"true":"false");
  c.print(",\"devices\":[");
  bool first=true;
  for(unsigned d=0;d<CONFIG_SLOTS;d++){
    const DeviceCache& dev=devices[d];
    if(!dev.id)continue;
    if(!first)c.print(',');
    first=false;
    if(!dev.id)continue;
    unsigned count=dev.ws100?9:DAC_FIELD_COUNT;
    c.print("{\"device_id\":\"m");c.print(d+1);
    c.print("\",\"slave_id\":");c.print(dev.id);
    c.print(",\"fields\":{");
    for(unsigned i=0;i<count;i++){
      if(i)c.print(',');
      const meters::Field& f=dev.ws100?meters::ws100[i]:dac_candidates[i];
      const Reading& v=dev.readings[i];
      c.print('"');c.print(f.name);c.print("\":{\"value\":");
      if(v.valid)c.print(v.value,3);else c.print("null");
      // Directional sign and separate energy counters were proven at DAC-3
      // (export) and DAC-4 (import) on 2026-12-07. Current remains an unsigned
      // magnitude even when active_power is negative; other fields have not
      // been metrologically verified. Preserve API field names for clients.
      if(!dev.ws100){
        bool direction_verified=(i==2 || i==7 || i==8);
        c.print(direction_verified
          ? ",\"verification\":\"direction_verified\""
          : ",\"verification\":\"provisional\"");
      }
      c.print(",\"status\":\"");c.print(json_status(v,i,dev.ws100));
      c.print("\",\"age_ms\":");
      if(v.valid)c.print(uint32_t(millis()-v.last_ok_ms));else c.print("null");
      c.print("}");
    }
    c.print("}}");c.flush();
  }
  c.println("]}");
}
static const char api_docs[] PROGMEM=R"apimd(# Energy Meter HA-FU — Local REST API

Firmware: `EM-HA-FU-1.2.3` · API version: **1** · Default endpoint: `http://192.168.5.200` (DHCP address, may change).

This document is served **by the RP2040 itself** at `GET /api/v1/docs.md`. The dashboard uses the same REST endpoints. No WebSocket, MQTT, Home Assistant discovery, TLS, or account-based authentication is currently implemented.

## HTTP endpoints

| Method | Path | Purpose |
| --- | --- | --- |
| GET | `/` or `/index.html` | Responsive HTML dashboard |
| GET | `/api/v1/info` | Firmware, uptime, polling, IP |
| GET | /api/v1/network | Network mode, MAC, IP, mask, gateway, DNS and LED status |
| POST | /api/v1/network | Set DHCP or static IPv4 from the local LAN |
| GET | `/api/v1/devices` | Active devices, stable slot, model, slave ID |
| GET | `/api/v1/measurements` | Current RAM-cached readings and freshness |
| GET | `/api/v1/config` | Current editable configuration and revision |
| POST | `/api/v1/config` | Add, update or delete a meter |
| GET | `/api/v1/docs.md` | This machine-readable Markdown documentation |

All GET responses except this Markdown page are JSON (`application/json; charset=utf-8`). Refreshing the measurements API does **not** initiate extra Modbus transactions.

## Example read-only requests

```bash
curl http://192.168.5.200/api/v1/info
curl http://192.168.5.200/api/v1/devices
curl http://192.168.5.200/api/v1/measurements
curl http://192.168.5.200/api/v1/config
curl -o energy-meter-api.md http://192.168.5.200/api/v1/docs.md
```

**GET /api/v1/info** JSON keys: `api_version` (integer), `firmware` (string), `uptime_ms` (integer), `polling` (boolean), `ip` (string).

**GET /api/v1/devices** returns `{"api_version":1,"devices":[...]}`. Each active device has `device_id` (stable slot-derived ID such as `m3`), `slot` (integer 1–32), `slave_id` (integer 1–247), `name` (UTF-8 string), `driver_type` (`ws100_1943` or `dac1100_v2_candidate`), `enabled` (boolean). Empty slots are omitted.

**GET /api/v1/measurements** returns `api_version`, `uptime_ms`, `polling`, and `devices`. Each device contains `device_id`, `slave_id` and a `fields` object. Individual field readings include `value` (number or null), `status` (`ok`, `stale`, `unknown`) and `age_ms` (integer or null); DAC1100 V2 entries also include `verification:"provisional"`. Do not interpret stale or unknown as zero.

**GET /api/v1/config** returns `schema_version:3`, `revision`, `read_only:false`, `requires_usb_unlock:false`, `max_devices:32`, `active_count` and the same active `devices` array.

## Modifying configuration (trusted LAN only)

`POST /api/v1/config` accepts a UTF-8 `text/plain` body, with **newline-separated fields**. Set `X-Local-Config: 1`. Browsers must use the same origin; the device rejects mismatched `Origin` if supplied. No login or USB PIN is required. **This is not authentication**: other clients on the trusted LAN can write. Do not expose port 80 to the Internet.

Add new device in first free slot:
```
add
17
dac
Workshop Meter
```

Update existing slot 3:
```
update
3
17
dac
Workshop Meter
```

Delete slot 3:
```
delete
3
```

Send as plain text with explicit newline characters:
```bash
curl -X POST http://192.168.5.200/api/v1/config \
  -H 'Content-Type: text/plain; charset=UTF-8' \
  -H 'X-Local-Config: 1' \
  --data-binary $'add\n17\ndac\nWorkshop Meter'
```

For success, the device replies `{"ok":true,"revision":17}` (revision varies). Invalid operations return HTTP 403 with `{"ok":false,"error":"..."}`. Possible errors include `duplicate`, `slot`, `slave`, `name`, `type`, `full`, `not_found`, `flash`, and `request_rejected`. There is currently no transactional batch endpoint or optimistic-concurrency header.

Rules: slave ID must be unique and 1–247; name must be 1–39 UTF-8 bytes and pass validation; driver type must be `ws` or `dac`; the hardware meter's own Modbus address is **not modified** by this API. Up to 32 slots can be configured. A device with no response remains configurable but shows unavailable readings.

## Measurement field keys

WS100-1943: `voltage_v`, `current_a`, `active_power_w`, `apparent_power_va`, `reactive_power_var`, `frequency_hz`, `power_factor`, `energy_import_kwh`, `energy_export_kwh`.

DAC1100 V2 (candidate mapping): `voltage_candidate_v`, `current_candidate_a`, `active_power_candidate_w`, `reactive_power_candidate_var`, `apparent_power_candidate_va`, `power_factor_candidate`, `frequency_candidate_hz`, `energy_import_candidate_kwh`, `energy_export_candidate_kwh`.

DAC power direction and separate import/export energy counters were functionally verified on 2026-12-07 (DAC-4 import, DAC-3 export); these fields report verification: direction_verified. DAC current reports magnitude rather than signed direction and other DAC fields remain verification: provisional. No calibrated metrology or billing-grade approval.

## Network settings and error LED

GET /api/v1/network returns mode (dhcp or static), mac (immutable RP2040-derived address), ip, mask, gateway, dns, link, connected, dhcp_ok, config_revision and led_mode.

POST /api/v1/network uses a text/plain body and the header X-Local-Config: 1. No login is implemented, so this is for a trusted local LAN only.

DHCP payload:
- dhcp

Static IPv4 payload is five newline-separated lines: static, IPv4 address, subnet mask, gateway and DNS address. Example:
1. static
2. 192.168.5.201
3. 255.255.248.0
4. 192.168.2.1
5. 192.168.2.1

The five lines above must be sent without numbered prefixes. IPv4 octets, contiguous mask, subnet membership and network/broadcast address are checked. IP conflicts are NOT detected; reserve the chosen address on the LAN. The device saves network settings in dual-bank flash and applies them two seconds after the HTTP reply. Open the new device URL after changing its IP address.

Emergency recovery through USB: the serial command net dhcp reset saves DHCP and restores network access. No unlock code.

Active-low ERROR LED D26/GP19 signals healthy with one brief 100ms pulse every three seconds, network warnings with two pulses, recent Modbus errors with three pulses and no Modbus readings for 60 seconds with a rapid flash. Diagnostic status: LED_MODE in the USB status output and led_mode in the network API.

## Operation and limitations

Modbus RTU: 9600 baud, 8N1; read-only field polling by the RP2040, nominal cadence ~10 seconds. With 32 active meters, actual refresh can exceed 10 seconds. Offline devices are backed off. Cached readings are served over HTTP. Network IP is obtained through DHCP. Configuration persists in two alternating CRC32-validated 4-KiB flash banks; a simulated interrupted write recovered correctly, but real power removal during write remains untested.

This document describes the deployed functionality as of firmware 1.2.3. Keep client integrations tolerant of unknown extra fields and non-finite/invalid data represented by null.


## Signed firmware OTA (EXPERIMENTAL - v1.3.0-ota laboratory)

OTA is included only in the special platformio_ota_lab.ini build. The published v1.2.3 release has no OTA endpoint. The OTA build must first be flashed over physical USB while recovery is accessible.

- GET /api/v1/ota: JSON status containing ota_supported, signature scheme, state, accepted/rejected counters and maximum binary size.
- POST /api/v1/ota: raw application/octet-stream body containing a binary firmware image followed immediately by its 256-byte RSA-2048/SHA-256 PKCS#1 v1.5 signature. No multipart or chunked transfer. Required header: X-OTA-Board: energy-meter-ha-fu/rp2040-w5500. Binary size from 16 KiB through 1,966,080 B; signature adds 256 B. The signature is verified using the public key embedded in firmware; private key is never part of firmware or Git.
- A rejected or incomplete upload does not issue the OTA bootloader command. The device returns HTTP 400. A valid upload returns a JSON result with ok=true, status=staged and reboot_in_ms=3000. The device reboots after the response. A status check after reconnect verifies the new firmware version.
- Build machine signing: powershell -File tools/ota_sign.ps1 -Binary .pio/build/ota_lab/firmware.bin -Output .pio/build/ota_lab/firmware.ota.
- Home Assistant or upload computer: python tools/ota_upload.py --url http://DEVICE-IP firmware.ota. HA needs only the already-signed OTA artifact, not the private signing key.
- HTTP on trusted LAN; RSA signing prevents firmware tampering but does not stop replay/downgrade to older signed images or denial of service from LAN devices. Use network isolation and an authenticated HTTPS reverse proxy for unattended deployment.
- The Arduino-Pico OTA bootloader can recover from certain interrupted copy operations but does NOT guarantee automatic recovery if a correctly signed yet malfunctioning firmware fails to initialize Ethernet. USB rescue remains necessary until bad-app recovery and power-cut tests pass.

)apimd";
static const char webpage[] PROGMEM=R"html(<!doctype html>
<html lang="de">
<head><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Energy Meter HA-FU | Dashboard</title>
<link rel="icon" type="image/svg+xml" sizes="any" href="data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAxMjggMTI4IiByb2xlPSJpbWciIGFyaWEtbGFiZWxsZWRieT0idGl0bGUgZGVzYyI+CiAgPHRpdGxlIGlkPSJ0aXRsZSI+RW5lcmd5IE1ldGVyIGljb248L3RpdGxlPgogIDxkZXNjIGlkPSJkZXNjIj5Sb3VuZGVkLXNxdWFyZSBlbmVyZ3kgbWV0ZXIgd2l0aCBwb3dlciBib2x0LCBNb2RidXMgYnVzIG5vZGVzIGFuZCBuZXR3b3JrIGNvbm5lY3Rpb248L2Rlc2M+CiAgPHJlY3QgeD0iNSIgeT0iNSIgd2lkdGg9IjExOCIgaGVpZ2h0PSIxMTgiIHJ4PSIyNSIgZmlsbD0iIzA5MmI0NyIvPgogIDxyZWN0IHg9IjEzIiB5PSIxMyIgd2lkdGg9IjEwMiIgaGVpZ2h0PSIxMDIiIHJ4PSIxOSIgZmlsbD0iIzEwM2M1YiIvPgogIDxyZWN0IHg9IjIyIiB5PSIyMyIgd2lkdGg9Ijg0IiBoZWlnaHQ9IjU5IiByeD0iMTIiIGZpbGw9IiNlY2ZhZmYiLz4KICA8cGF0aCBkPSJNMzcgNTVhMjcgMjcgMCAwIDEgNTQgMCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjYjdkNWUwIiBzdHJva2Utd2lkdGg9IjgiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik0zNyA1NWEyNyAyNyAwIDAgMSAxOC0yNSIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjMmQ5Y2RiIiBzdHJva2Utd2lkdGg9IjgiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik01NSAzMGEyNyAyNyAwIDAgMSAzNiAyNSIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjMDBiOGE5IiBzdHJva2Utd2lkdGg9IjgiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxjaXJjbGUgY3g9IjY0IiBjeT0iNTYiIHI9IjYiIGZpbGw9IiMwOTJiNDciLz4KICA8cGF0aCBkPSJNNjQgNTZsMTctMTkiIHN0cm9rZT0iIzA5MmI0NyIgc3Ryb2tlLXdpZHRoPSI2IiBzdHJva2UtbGluZWNhcD0icm91bmQiLz4KICA8cGF0aCBkPSJNNjQgMzcgNTIgNjBoMTFsLTUgMTggMjAtMjZINjZ6IiBmaWxsPSIjZmZiMDJlIiBzdHJva2U9IiNlOThkMTUiIHN0cm9rZS13aWR0aD0iMSIgc3Ryb2tlLWxpbmVqb2luPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik0yOSA5Nmg3MCIgc3Ryb2tlPSIjMzZiZGQyIiBzdHJva2Utd2lkdGg9IjUiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxjaXJjbGUgY3g9IjM1IiBjeT0iOTYiIHI9IjciIGZpbGw9IiMwOTJiNDciIHN0cm9rZT0iIzc5ZTFlMyIgc3Ryb2tlLXdpZHRoPSI0Ii8+CiAgPGNpcmNsZSBjeD0iNjQiIGN5PSI5NiIgcj0iNyIgZmlsbD0iIzA5MmI0NyIgc3Ryb2tlPSIjNzllMWUzIiBzdHJva2Utd2lkdGg9IjQiLz4KICA8Y2lyY2xlIGN4PSI5MyIgY3k9Ijk2IiByPSI3IiBmaWxsPSIjMDkyYjQ3IiBzdHJva2U9IiM3OWUxZTMiIHN0cm9rZS13aWR0aD0iNCIvPgogIDxwYXRoIGQ9Ik0zNSAxMDN2Nm0yOS02djZtMjktNnY2IiBzdHJva2U9IiM3OWUxZTMiIHN0cm9rZS13aWR0aD0iMyIgc3Ryb2tlLWxpbmVjYXA9InJvdW5kIi8+Cjwvc3ZnPg==">
<meta name="theme-color" content="#092b47">
<style>
:root{color-scheme:dark;--bg:#0b141f;--surface:#152534;--raised:#1c3041;--edge:#30485b;--text:#eef6fa;--muted:#a2bbcc;--good:#6ee0ba;--amber:#fbd18d;--red:#ff9da0;--blue:#8ebeff}
*{box-sizing:border-box}body{margin:0;color:var(--text);background:radial-gradient(ellipse at 70% -30%,#224157 0,#0b141f 62%);font:15px/1.5 system-ui,-apple-system,Segoe UI,Arial,sans-serif;min-height:100vh}
.shell{max-width:1180px;margin:auto;padding:20px 24px 48px}.top{display:flex;justify-content:space-between;align-items:flex-start;gap:14px;flex-wrap:wrap;padding:16px 0}
.overline{color:var(--good);letter-spacing:.13em;text-transform:uppercase;font-size:12px;font-weight:800}h1{font-size:clamp(25px,3vw,37px);letter-spacing:-.04em;margin:4px 0}p{color:var(--muted);margin:7px 0}.lang{display:flex;gap:7px;align-items:center}
select,input,button{font:inherit;border:1px solid #536e82;border-radius:9px;padding:9px 11px;background:#102131;color:var(--text);max-width:100%}button{cursor:pointer;background:#245d66;font-weight:650}button:hover{filter:brightness(1.13)}button:disabled{opacity:.5;cursor:default}
button:focus-visible,input:focus-visible,select:focus-visible,a:focus-visible{outline:2px solid #83caff;outline-offset:3px}
a{color:var(--blue)}.status{margin:20px 0 16px;display:flex;gap:20px;align-items:center;background:var(--surface);border:1px solid var(--edge);border-radius:16px;padding:22px}
.status[data-state=live]{border-color:#326f60}.status[data-state=offline]{border-color:#945c5e}.status-icon{width:53px;height:53px;display:grid;place-items:center;flex-shrink:0;border-radius:14px;background:#254b4d;color:var(--good);font-size:24px}
.status-icon:before{content:"";height:17px;width:17px;border-radius:50%;background:currentColor;box-shadow:0 0 0 8px #6ee0ba1a;animation:pulse 1.8s infinite}
.status[data-state=offline] .status-icon{color:var(--red)}.status[data-state=loading] .status-icon{color:var(--amber)}
@keyframes pulse{50%{box-shadow:0 0 0 14px #6ee0ba03;opacity:.65}}
.status-main{font-size:clamp(19px,2.4vw,25px);font-weight:750;line-height:1.2}.status-sub{font-size:13px;color:var(--muted);margin-top:5px}
.tabs{display:flex;gap:8px;align-items:center;flex-wrap:wrap;border-bottom:1px solid var(--edge);margin:16px 0 24px;padding-bottom:11px}
.tab{padding:10px 19px;background:transparent;color:var(--muted);border:1px solid transparent}.tab[aria-selected=true]{background:#244153;color:#fff;border-color:#416073}
.card{background:var(--surface);border:1px solid var(--edge);border-radius:14px;padding:21px;margin-bottom:16px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(320px,1fr));gap:16px}.grid .card{margin:0}
h2{font-size:21px;margin:0 0 14px}h3{font-size:16px;margin:6px 0}small,.hint{font-size:13px;color:var(--muted)}
.table-scroll{overflow:auto}table{width:100%;border-collapse:collapse;line-height:1.45}th,td{text-align:left;padding:9px 7px;border-bottom:1px solid #304554}th{font-size:12px;color:var(--muted);font-weight:650}td.num,th.num{text-align:right;font-variant-numeric:tabular-nums}
.state-good{color:var(--good)}.state-bad,.warn{color:var(--amber)}.status-pill{display:inline-block;background:#254b4d;border:1px solid #356f68;border-radius:99px;color:var(--good);padding:3px 9px;font-size:12px}
.sub{font-size:13px;color:var(--muted);margin:-7px 0 12px}.manage-table{min-width:730px}.manage-table input.name{width:220px}.manage-table input.slave{width:80px}.manage-table select{max-width:200px}
.secondary{background:#1b3444;color:#dcebf6;border-color:#48697d}.danger{background:#4b2834;border-color:#975968;color:#ffdce0}.buttons{display:flex;gap:6px;flex-wrap:wrap}
.add-controls{display:flex;gap:12px;flex-wrap:wrap;align-items:flex-end}.add-controls label{display:flex;flex-direction:column;gap:5px;color:var(--muted);font-size:13px}.add-controls label input{width:190px}
.settings-toolbar{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;margin-bottom:12px}
.settings-toolbar h2{margin:0}.toolbar-actions{display:flex;gap:8px;margin-left:auto}
.manage-table{width:100%;min-width:800px}.manage-table th:last-child,.manage-table td:last-child{text-align:right}
.manage-table .buttons{justify-content:flex-end;flex-wrap:nowrap;gap:8px}
.manage-table td{vertical-align:middle}
.manage-table .name{width:100%;min-width:155px}
.manage-table .slave{width:95px}
.manage-table select{width:100%;min-width:145px}
.manage-table tr.is-dirty{background:rgba(142,190,255,.07)}
.manage-table tr.is-dirty .save{border-color:var(--good)}
.add-controls{display:grid;grid-template-columns:minmax(200px,2fr) minmax(110px,1fr) minmax(190px,1.3fr) auto;gap:12px;align-items:end}
.add-controls label{min-width:0}.add-controls label input,.add-controls label select{width:100%}
.add-controls .primary-action{justify-self:end;white-space:nowrap}
.settings-actions{justify-content:flex-end;align-items:center;margin-top:12px;gap:8px}
.settings-help{font-size:13px;color:var(--muted);margin:7px 0 12px}
.modal .buttons{justify-content:flex-end}
@media(max-width:780px){.add-controls{grid-template-columns:repeat(2,minmax(0,1fr))}.add-controls .primary-action{grid-column:1/-1;justify-self:stretch}.manage-table{min-width:730px}}
@media(max-width:460px){.add-controls{grid-template-columns:minmax(0,1fr)}.add-controls .primary-action{grid-column:auto}.settings-toolbar{align-items:flex-start}}

#message{min-height:20px;color:var(--good);font-size:13px;margin:10px 0}.hidden,[hidden]{display:none!important}
.api-link{display:inline-flex;align-items:center;gap:7px;border:1px solid #48768c;background:#1f3a4b;border-radius:10px;padding:10px 14px;text-decoration:none;font-weight:650}
pre{max-height:430px;overflow:auto;white-space:pre-wrap;overflow-wrap:anywhere;line-height:1.55;border:1px solid #30485b;border-radius:12px;padding:18px;background:#0a1a28;color:#d8e9f4;font:13px/1.6 ui-monospace,SFMono-Regular,Consolas,monospace}
.modal-layer{position:fixed;inset:0;background:#030a13b8;display:grid;place-items:center;z-index:10;padding:18px}.modal{width:min(460px,100%);background:#1b3042;border:1px solid #567283;border-radius:18px;padding:26px;box-shadow:0 28px 75px #0009}.modal h2{margin-bottom:8px}.modal .buttons{justify-content:flex-end;margin-top:24px}
footer{margin-top:25px;border-top:1px solid var(--edge);padding-top:14px;font-size:12px;color:var(--muted)}
@media(max-width:600px){.shell{padding:12px}.status{gap:12px;padding:16px}.status-icon{width:44px;height:44px}.tab{padding:10px 12px}.grid{grid-template-columns:1fr}}
@media(prefers-reduced-motion:reduce){.status-icon:before{animation:none}}

.action-icon{display:inline-flex;align-items:center;gap:7px;white-space:nowrap}
.action-icon svg{width:17px;height:17px;flex-shrink:0;stroke:currentColor;fill:none;stroke-width:1.9;stroke-linecap:round;stroke-linejoin:round}
.md-view{background:#0d1d2b;border:1px solid var(--edge);border-radius:12px;padding:20px;max-height:70vh;overflow:auto;color:var(--text);line-height:1.65}
.md-view h1{font-size:25px;margin:0 0 16px}.md-view h2{font-size:20px;margin:24px 0 10px;padding-bottom:6px;border-bottom:1px solid var(--edge)}
.md-view h3{font-size:16px;margin:18px 0 8px}.md-view p{margin:11px 0;color:var(--text)}
.md-view ul{padding-left:22px}.md-view li{margin:5px 0}
.md-view code{background:#1b3444;color:#a6e2fc;border-radius:4px;padding:2px 5px;font:13px ui-monospace,Consolas,monospace}
.md-view pre{max-height:none;white-space:pre;overflow:auto;background:#081621;margin:12px 0;padding:14px}
.md-view pre code{background:none;color:#dcebf7;padding:0}
.md-view .table-scroll{margin:12px 0;border:1px solid var(--edge);border-radius:8px}.md-view table{min-width:500px}
.md-view th,.md-view td{vertical-align:top}
.brand-heading{display:flex;align-items:center;gap:12px}.brand-icon{width:44px;height:44px;flex-shrink:0}@media(max-width:480px){.brand-icon{width:32px;height:32px}.brand-heading{gap:8px}}
</style></head>
<body>
<div class="shell">
<header class="top">
<div><div class="overline">RP2040 · RS485 / Modbus RTU</div><h1 class="brand-heading"><img class="brand-icon" src="data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAxMjggMTI4IiByb2xlPSJpbWciIGFyaWEtbGFiZWxsZWRieT0idGl0bGUgZGVzYyI+CiAgPHRpdGxlIGlkPSJ0aXRsZSI+RW5lcmd5IE1ldGVyIGljb248L3RpdGxlPgogIDxkZXNjIGlkPSJkZXNjIj5Sb3VuZGVkLXNxdWFyZSBlbmVyZ3kgbWV0ZXIgd2l0aCBwb3dlciBib2x0LCBNb2RidXMgYnVzIG5vZGVzIGFuZCBuZXR3b3JrIGNvbm5lY3Rpb248L2Rlc2M+CiAgPHJlY3QgeD0iNSIgeT0iNSIgd2lkdGg9IjExOCIgaGVpZ2h0PSIxMTgiIHJ4PSIyNSIgZmlsbD0iIzA5MmI0NyIvPgogIDxyZWN0IHg9IjEzIiB5PSIxMyIgd2lkdGg9IjEwMiIgaGVpZ2h0PSIxMDIiIHJ4PSIxOSIgZmlsbD0iIzEwM2M1YiIvPgogIDxyZWN0IHg9IjIyIiB5PSIyMyIgd2lkdGg9Ijg0IiBoZWlnaHQ9IjU5IiByeD0iMTIiIGZpbGw9IiNlY2ZhZmYiLz4KICA8cGF0aCBkPSJNMzcgNTVhMjcgMjcgMCAwIDEgNTQgMCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjYjdkNWUwIiBzdHJva2Utd2lkdGg9IjgiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik0zNyA1NWEyNyAyNyAwIDAgMSAxOC0yNSIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjMmQ5Y2RiIiBzdHJva2Utd2lkdGg9IjgiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik01NSAzMGEyNyAyNyAwIDAgMSAzNiAyNSIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjMDBiOGE5IiBzdHJva2Utd2lkdGg9IjgiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxjaXJjbGUgY3g9IjY0IiBjeT0iNTYiIHI9IjYiIGZpbGw9IiMwOTJiNDciLz4KICA8cGF0aCBkPSJNNjQgNTZsMTctMTkiIHN0cm9rZT0iIzA5MmI0NyIgc3Ryb2tlLXdpZHRoPSI2IiBzdHJva2UtbGluZWNhcD0icm91bmQiLz4KICA8cGF0aCBkPSJNNjQgMzcgNTIgNjBoMTFsLTUgMTggMjAtMjZINjZ6IiBmaWxsPSIjZmZiMDJlIiBzdHJva2U9IiNlOThkMTUiIHN0cm9rZS13aWR0aD0iMSIgc3Ryb2tlLWxpbmVqb2luPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik0yOSA5Nmg3MCIgc3Ryb2tlPSIjMzZiZGQyIiBzdHJva2Utd2lkdGg9IjUiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxjaXJjbGUgY3g9IjM1IiBjeT0iOTYiIHI9IjciIGZpbGw9IiMwOTJiNDciIHN0cm9rZT0iIzc5ZTFlMyIgc3Ryb2tlLXdpZHRoPSI0Ii8+CiAgPGNpcmNsZSBjeD0iNjQiIGN5PSI5NiIgcj0iNyIgZmlsbD0iIzA5MmI0NyIgc3Ryb2tlPSIjNzllMWUzIiBzdHJva2Utd2lkdGg9IjQiLz4KICA8Y2lyY2xlIGN4PSI5MyIgY3k9Ijk2IiByPSI3IiBmaWxsPSIjMDkyYjQ3IiBzdHJva2U9IiM3OWUxZTMiIHN0cm9rZS13aWR0aD0iNCIvPgogIDxwYXRoIGQ9Ik0zNSAxMDN2Nm0yOS02djZtMjktNnY2IiBzdHJva2U9IiM3OWUxZTMiIHN0cm9rZS13aWR0aD0iMyIgc3Ryb2tlLWxpbmVjYXA9InJvdW5kIi8+Cjwvc3ZnPg==" width="44" height="44" alt="" aria-hidden="true">Energy Meter HA-FU</h1><p data-i18n="subtitle">Lokales Energie-Monitoring in Echtzeit</p></div>
<label class="lang"><span data-i18n="language">Sprache</span><select id="language" aria-label="Language"><option value="de">Deutsch</option><option value="en">English</option></select></label>
</header>
<div id="status" class="status" data-state="loading" role="status" aria-live="polite">
<div class="status-icon" aria-hidden="true"></div><div><div id="status-main" class="status-main">Verbindung wird aufgebaut …</div><div id="status-sub" class="status-sub">Gateway und Messwerte werden geladen.</div></div>
</div>
<nav class="tabs" role="tablist" aria-label="Main navigation">
<button type="button" class="tab" data-tab="meters" id="tab-meters" role="tab" aria-selected="true" aria-controls="panel-meters" data-i18n="meters">Messwerte</button>
<button type="button" class="tab" data-tab="settings" id="tab-settings" role="tab" aria-selected="false" aria-controls="panel-settings" data-i18n="settings">Geräteverwaltung</button>
<button type="button" class="tab" data-tab="api" id="tab-api" role="tab" aria-selected="false" aria-controls="panel-api" data-i18n="api">API & Dokumentation</button>
</nav>
<main>
<section id="panel-meters" role="tabpanel" aria-labelledby="tab-meters"><h2 data-i18n="livevalues">Aktuelle Messwerte</h2><div id="meters" class="grid"><div class="card" data-i18n="loading">Lade Messwerte …</div></div></section>
<section id="panel-settings" role="tabpanel" aria-labelledby="tab-settings" hidden>
<div class="card"><div class="settings-toolbar"><h2 data-i18n="settings">Geräteverwaltung</h2><div class="toolbar-actions"><button class="secondary" id="cfg-refresh" type="button" data-i18n="configRefresh">Zählerliste neu laden</button></div></div><p data-i18n="manageinfo">Zähler ohne Neustart hinzufügen, ändern oder löschen. Die physische Modbus-Adresse am Zähler ändert sich dadurch nicht.</p>
<p class="settings-help" data-i18n="configHelp">Name: 1–39 UTF-8-Bytes (z. B. 39 einfache Buchstaben). Slave-ID: 1–247. „Zeile speichern“ speichert nur diesen Zähler.</p>
<div class="table-scroll"><table class="manage-table"><thead><tr><th data-i18n="slot">Slot</th><th data-i18n="name">Name</th><th data-i18n="slaveid">Slave-ID</th><th data-i18n="type">Zählertyp</th><th data-i18n="actions">Aktionen</th></tr></thead><tbody id="cfg-rows"></tbody></table></div>
<p class="hint" id="cfg-info" data-i18n="loading">Laden …</p></div>
<div class="card"><h2 data-i18n="addmeter">Neuen Zähler hinzufügen</h2><div class="add-controls">
<label><span data-i18n="name">Name</span><input id="new-name" type="text" maxlength="39" placeholder="z. B. Werkstatt"></label>
<label><span data-i18n="slaveid">Slave-ID</span><input id="new-slave" type="number" min="1" max="247" value="5"></label>
<label><span data-i18n="type">Zählertyp</span><select id="new-type"><option value="ws">B+G WS100-1943</option><option value="dac">DAC1100 V2</option></select></label>
<button id="add-btn" type="button" class="primary-action" data-i18n="add">Hinzufügen</button></div><p id="message" aria-live="polite"></p>
<p class="hint" data-i18n="managehint">Bis zu 32 Geräte; eindeutige Slave-ID 1–247. Speicherung über zwei Flash-Bänke. Zugriff nur im vertrauenswürdigen LAN.</p></div>
<div class="card" id="network-card">
<h2 data-i18n="netheading">Netzwerkeinstellungen</h2>
<p data-i18n="netinfo">DHCP oder feste IPv4-Adresse. Die MAC-Adresse bleibt unverändert. Änderungen werden im A/B-Flash gespeichert und anschließend auf Ethernet angewandt.</p>
<div class="add-controls">
<label><span data-i18n="netmode">IP-Zuweisung</span><select id="net-mode"><option value="dhcp">DHCP</option><option value="static" data-i18n="static">Feste IP</option></select></label>
<label><span data-i18n="netip">IPv4-Adresse</span><input id="net-ip" placeholder="192.168.5.200" inputmode="decimal"></label>
<label><span data-i18n="netmask">Subnetzmaske</span><input id="net-mask" placeholder="255.255.248.0" inputmode="decimal"></label>
<label><span data-i18n="netgw">Gateway</span><input id="net-gateway" placeholder="192.168.2.1" inputmode="decimal"></label>
<label>DNS <input id="net-dns" placeholder="192.168.2.1" inputmode="decimal"></label>
</div>
<p class="hint"><span data-i18n="netmac">MAC-Adresse:</span> <code id="net-mac">–</code> · <span data-i18n="netcurrent">Aktuelle IP:</span> <code id="net-current">–</code> · <span id="net-led">–</span></p>
<div class="buttons settings-actions"><button id="net-reset" type="button" class="secondary" data-i18n="netrefresh">Werte neu laden</button><button id="net-save" type="button" data-i18n="netsave">Netzwerk übernehmen</button></div>
<p id="net-message" aria-live="polite"></p>
<p class="warn" data-i18n="netwarning">Achtung: Eine geänderte feste IP kann die aktuelle Webseite unterbrechen. Verwende dann die neue IP-Adresse. Prüfe IP-Konflikte vorher am Router/Switch. Im Notfall ist über USB „net dhcp reset“ möglich.</p>
</div>
<div class="card" id="firmware-card">
<h2 data-i18n="fwheading">Firmware aktualisieren</h2>
<p class="hint" data-i18n="fwdescription">Installierte Version ansehen, GitHub Releases prüfen und ein signiertes OTA-Paket hochladen.</p>
<p><strong data-i18n="fwinstalled">Installierte Firmware:</strong> <code id="fw-installed">…</code></p>
<p><strong data-i18n="fwrelease">Neuester GitHub Release:</strong> <code id="fw-release">…</code>
<a id="fw-release-link" target="_blank" rel="noopener noreferrer" href="https://github.com/dayaftereh/energy-meter-ha-fu/releases" data-i18n="fwreleases">Releases öffnen</a></p>
<p><strong data-i18n="fwstate">OTA-Status:</strong> <span id="fw-state">…</span></p>
<div class="buttons"><button id="fw-check" type="button" class="secondary" data-i18n="fwcheck">Nach Updates suchen</button></div>
<p class="hint" data-i18n="fwsafety">Nur signierte .ota-Dateien. USB-Recovery muss verfügbar sein: Ein fehlerhaftes, gültig signiertes Update ist nicht automatisch rücksetzbar. Nicht während des Updates ausschalten.</p>
<label><span data-i18n="fwfile">Signiertes OTA-Paket (.ota)</span>
<input id="fw-file" type="file" accept=".ota,application/octet-stream"></label>
<div class="buttons"><button id="fw-upload" type="button" disabled data-i18n="fwupload">Firmware installieren</button></div>
<p id="fw-message" role="status" aria-live="polite"></p>
</div>
</section>
<section id="panel-api" role="tabpanel" aria-labelledby="tab-api" hidden>
<div class="card"><h2 data-i18n="apidocs">REST-API Dokumentation</h2><p data-i18n="apiinfo">Die Dokumentation wird direkt vom RP2040 ausgeliefert. Sie ist für Menschen und KI-Agenten als Markdown abrufbar.</p>
<div class="buttons"><a class="api-link" href="/api/v1/docs.md" target="_blank" rel="noopener" data-i18n="openmd">Markdown öffnen</a>
<a class="api-link" href="/api/v1/docs.md" download="energy-meter-ha-fu-api.md" data-i18n="downloadmd">Markdown herunterladen</a></div>
<p class="hint"><code>GET /api/v1/docs.md</code> · <code>GET /api/v1/measurements</code> · <code>POST /api/v1/config</code></p>
<h3 data-i18n="preview">Dokumentation (Live-Vorschau)</h3><div id="api-md" class="md-view" data-i18n="loading">Laden …</div></div>
</section>
</main>
<footer><span data-i18n="footer">Modbus-Abfrage alle ~10 Sekunden · Kein zusätzliches Bus-Polling durch das Dashboard · DAC1100-V2-Register noch vorläufig</span></footer>
</div>
<div class="modal-layer" id="delete-modal" hidden>
<div class="modal" role="dialog" aria-modal="true" aria-labelledby="modal-title" aria-describedby="modal-description">
<h2 id="modal-title" data-i18n="deleteTitle">Zähler entfernen?</h2>
<p id="modal-description"></p>
<div class="buttons"><button id="modal-cancel" class="secondary" data-i18n="cancel">Abbrechen</button><button id="modal-confirm" class="danger" data-i18n="delete">Löschen</button></div>
</div></div>
<script>
const $=id=>document.getElementById(id);
const icons={
save:'<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M4 3h13l4 4v14H3V3h1zm3 0v7h10V3M7 21v-8h10v8M14 4v4"/></svg>',
delete:'<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M4 7h16M9 7V4h6v3m-9 0 1 14h10l1-14M10 11v6m4-6v6"/></svg>',
add:'<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 5v14M5 12h14"/></svg>'
};
function iconButton(kind,label){return '<span class="action-icon">'+icons[kind]+'<span>'+esc(label)+'</span></span>';}

const tr={
de:{subtitle:'Lokales Energie-Monitoring in Echtzeit',language:'Sprache',meters:'Messwerte',settings:'Geräteverwaltung',api:'API & Dokumentation',livevalues:'Aktuelle Messwerte',value:'Messwert',stateLabel:'Status',loading:'Lade Daten …',slot:'Slot',name:'Name',slaveid:'Slave-ID',type:'Zählertyp',actions:'Aktionen',manageinfo:'Zähler ohne Neustart hinzufügen, ändern oder löschen. Die physische Modbus-Adresse am Zähler ändert sich dadurch nicht.',addmeter:'Neuen Zähler hinzufügen',add:'Hinzufügen',save:'Speichern',delete:'Löschen',cancel:'Abbrechen',deleteTitle:'Zähler entfernen?',deleteQuestion:'Diesen Zähler wirklich aus der Konfiguration löschen?',managehint:'Bis zu 32 Geräte; eindeutige Slave-ID 1–247. Speicherung über zwei Flash-Bänke. Zugriff nur im vertrauenswürdigen LAN.',apidocs:'REST-API Dokumentation',apiinfo:'Die Dokumentation wird direkt vom RP2040 ausgeliefert. Sie ist für Menschen und KI-Agenten als Markdown abrufbar.',openmd:'Markdown öffnen',downloadmd:'Markdown herunterladen',preview:'Dokumentation (Live-Vorschau)',footer:'Modbus-Abfrage alle ~10 Sekunden · Kein zusätzliches Bus-Polling durch das Dashboard · DAC1100-V2-Register noch vorläufig',connecting:'Verbindung wird aufgebaut …',connectingSub:'Gateway und Messwerte werden geladen.',online:'Gateway online · Modbus aktiv',paused:'Gateway online · Polling pausiert',onlineSub:'Laufzeit {s} s · {n} Zähler · aktualisiert alle 10 s',offline:'Verbindung unterbrochen',offlineSub:'Erneuter Verbindungsversuch folgt automatisch · {reason}',current:'Aktuell',stale:'Veraltet',unknown:'Noch kein Wert',age:'{s} s alt',provisional:'Weitere Messwerte vorläufig',configStatus:'Revision {rev} · {n} / {max} Geräte',saved:'Gespeichert · Revision {rev}',added:'Zähler hinzugefügt · Revision {rev}',deleted:'Zähler gelöscht · Revision {rev}',failed:'Fehler: {message}',invalidName:'Name muss 1 bis 39 UTF-8-Bytes lang sein.',invalidId:'Slave-ID muss zwischen 1 und 247 liegen.',waiting:'Verarbeite Änderung …'},
en:{subtitle:'Live local energy monitoring',language:'Language',meters:'Measurements',settings:'Device management',api:'API & documentation',livevalues:'Live readings',value:'Value',stateLabel:'Status',loading:'Loading data …',slot:'Slot',name:'Name',slaveid:'Slave ID',type:'Meter type',actions:'Actions',manageinfo:'Add, edit or remove meters without rebooting. This does not change the physical meter Modbus address.',addmeter:'Add a new meter',add:'Add meter',save:'Save',delete:'Remove',cancel:'Cancel',deleteTitle:'Remove meter?',deleteQuestion:'Remove this meter from configuration?',managehint:'Up to 32 devices; unique slave ID 1–247. Dual-bank flash persistence. Trusted LAN only.',apidocs:'REST API documentation',apiinfo:'The RP2040 serves the API documentation directly. Download Markdown for humans and AI agents.',openmd:'Open Markdown',downloadmd:'Download Markdown',preview:'Documentation (live preview)',footer:'Modbus polling ~10 seconds · Dashboard does not add bus queries · DAC1100 V2 mapping is provisional',connecting:'Connecting to gateway …',connectingSub:'Loading gateway and measurements.',online:'Gateway online · Modbus active',paused:'Gateway online · polling paused',onlineSub:'Uptime {s} s · {n} meters · refreshes every 10 s',offline:'Connection interrupted',offlineSub:'Automatic reconnection pending · {reason}',current:'Current',stale:'Stale',unknown:'No reading yet',age:'{s} s old',provisional:'Other measurements remain provisional',configStatus:'Revision {rev} · {n} / {max} meters',saved:'Saved · revision {rev}',added:'Meter added · revision {rev}',deleted:'Meter removed · revision {rev}',failed:'Error: {message}',invalidName:'Name must be 1–39 UTF-8 bytes.',invalidId:'Slave ID must be between 1 and 247.',waiting:'Applying change …'}};
Object.assign(tr.de,{netheading:'Netzwerkeinstellungen',netinfo:'DHCP oder feste IPv4-Adresse. Die MAC-Adresse bleibt unverändert. Änderungen werden im A/B-Flash gespeichert und dann angewandt.',netmode:'IP-Zuweisung',static:'Feste IP',netip:'IPv4-Adresse',netmask:'Subnetzmaske',netgw:'Gateway',netmac:'MAC-Adresse:',netcurrent:'Aktuelle IP:',netsave:'Netzwerk übernehmen',netrefresh:'Werte neu laden',netwarning:'Achtung: Eine feste IP kann die Verbindung unterbrechen. Verwende danach die neue Adresse und prüfe vorher IP-Konflikte. Notfall-Wiederherstellung via USB: net dhcp reset.',netsaved:'Netzwerk gespeichert. Neue Adresse: {url} – bitte diese Adresse öffnen.',netunchanged:'Netzwerkeinstellungen unverändert.',neterror:'Netzwerkänderung fehlgeschlagen: {reason}',netled:'LED: {state}'});
Object.assign(tr.en,{netheading:'Network settings',netinfo:'DHCP or static IPv4. MAC address is immutable. Settings are saved in dual-bank flash before Ethernet is reconfigured.',netmode:'IP assignment',static:'Static IP',netip:'IPv4 address',netmask:'Subnet mask',netgw:'Gateway',netmac:'MAC address:',netcurrent:'Current IP:',netsave:'Apply network settings',netrefresh:'Reload values',netwarning:'Warning: A static IP may disconnect this browser. Open the new address afterwards and check for IP conflicts first. Emergency recovery via USB: net dhcp reset.',netsaved:'Network settings saved. New address: {url} – open this address.',netunchanged:'Network settings unchanged.',neterror:'Network change failed: {reason}',netled:'LED: {state}'});
const labelMap={voltage_v:['Spannung','Voltage','V'],current_a:['Strom','Current','A'],active_power_w:['Wirkleistung','Active power','W'],apparent_power_va:['Scheinleistung','Apparent power','VA'],reactive_power_var:['Blindleistung','Reactive power','var'],frequency_hz:['Netzfrequenz','Frequency','Hz'],power_factor:['Leistungsfaktor','Power factor',''],energy_import_kwh:['Energiebezug','Energy import','kWh'],energy_export_kwh:['Energieeinspeisung','Energy export','kWh'],voltage_candidate_v:['Spannung','Voltage','V'],current_candidate_a:['Strom','Current','A'],active_power_candidate_w:['Wirkleistung','Active power','W'],reactive_power_candidate_var:['Blindleistung','Reactive power','var'],apparent_power_candidate_va:['Scheinleistung','Apparent power','VA'],power_factor_candidate:['Leistungsfaktor','Power factor',''],frequency_candidate_hz:['Netzfrequenz','Frequency','Hz'],energy_import_candidate_kwh:['Energiebezug','Energy import','kWh'],energy_export_candidate_kwh:['Energieeinspeisung','Energy export','kWh']};
const fwTr={
 de:{fwheading:'Firmware aktualisieren',fwdescription:'Installierte Version prüfen, GitHub Releases abfragen und ein signiertes OTA-Paket hochladen.',fwinstalled:'Installierte Firmware:',fwrelease:'Neuester GitHub Release:',fwreleases:'Releases öffnen',fwstate:'OTA-Status:',fwcheck:'Nach Updates suchen',fwsafety:'Nur signierte .ota-Dateien. USB-Recovery bereithalten: fehlerhafte signierte Firmware ist nicht automatisch rücksetzbar. Stromversorgung beim Update nicht trennen.',fwfile:'Signiertes OTA-Paket (.ota)',fwupload:'Firmware installieren'},
 en:{fwheading:'Update firmware',fwdescription:'Check installed version, GitHub Releases and upload a signed OTA package.',fwinstalled:'Installed firmware:',fwrelease:'Latest GitHub release:',fwreleases:'Open releases',fwstate:'OTA status:',fwcheck:'Check for updates',fwsafety:'Signed .ota files only. Keep USB recovery available: a validly signed faulty image may not automatically recover. Do not remove power during update.',fwfile:'Signed OTA package (.ota)',fwupload:'Install firmware'}
};
Object.assign(tr.de,fwTr.de);Object.assign(tr.en,fwTr.en);
Object.assign(tr.de,{configRefresh:'Zählerliste neu laden',configHelp:'Name: 1–39 UTF-8-Bytes (bis zu 39 einfache Zeichen). Slave-ID: 1–247. „Zeile speichern“ übernimmt nur diesen Zähler.',saveRow:'Zeile speichern',saveHint:'Nur diesen Zähler speichern',configReloadConfirm:'Nicht gespeicherte Änderungen verwerfen und Zählerliste neu laden?',configReloaded:'Zählerliste neu geladen.',unsaved:'Ungespeicherte Änderungen',deleteQuestion:'Diesen Zähler wirklich löschen? Dieser Schritt entfernt ihn aus der Konfiguration.'});
Object.assign(tr.en,{configRefresh:'Reload meter list',configHelp:'Name: 1–39 UTF-8 bytes (up to 39 basic characters). Slave ID: 1–247. “Save row” applies only to this meter.',saveRow:'Save row',saveHint:'Save this meter only',configReloadConfirm:'Discard unsaved edits and reload the meter list?',configReloaded:'Meter list reloaded.',unsaved:'Unsaved changes',deleteQuestion:'Really remove this meter? This removes it from the configuration.'});

let lang='de',tab='meters',last=null,configRev=-1,modalResolve=null,working=false;
const t=(key,values={})=>(tr[lang][key]||key).replace(/\{(\w+)\}/g,(_,k)=>values[k]===undefined?'':String(values[k]));
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
function setStatus(state,main,sub){$('status').dataset.state=state;$('status-main').textContent=main;$('status-sub').textContent=sub;}
function translate(){document.documentElement.lang=lang;document.querySelectorAll('[data-i18n]').forEach(x=>{if(x.id==='api-md'&&x.dataset.loaded)return;if(x.id==='add-btn'||x.id==='modal-confirm'){x.innerHTML=iconButton(x.id==='add-btn'?'add':'delete',t(x.dataset.i18n));}else x.textContent=t(x.dataset.i18n)});configRev=-1;if(last)render(last);else setStatus('loading',t('connecting'),t('connectingSub'));}
function switchTab(name){tab=name;document.querySelectorAll('.tab').forEach(x=>x.setAttribute('aria-selected',String(x.dataset.tab===name)));['meters','settings','api'].forEach(x=>{$('panel-'+x).hidden=x!==name});if(name==='api')fetchDocs();if(name==='settings'){loadNetwork();refreshFirmware();}}
document.querySelectorAll('.tab').forEach(x=>x.addEventListener('click',()=>switchTab(x.dataset.tab)));
$('language').addEventListener('change',e=>{lang=e.target.value;try{localStorage.setItem('em-lang',lang)}catch(_){}translate()});
try{const saved=localStorage.getItem('em-lang');if(saved==='en')lang='en'}catch(_){}
$('language').value=lang;
const getJSON=async path=>{const r=await fetch(path,{cache:'no-store',signal:AbortSignal.timeout(8000)});if(!r.ok)throw Error('HTTP '+r.status);return r.json()};
function renderMeters(dev,dat){
const names=new Map(dev.devices.map(d=>[d.slave_id,d.name]));
$('meters').innerHTML=dat.devices.map(d=>{
const fields=Object.entries(d.fields).map(([k,v])=>{
 const l=labelMap[k]||[k,k,''],unit=l[2];
 const value=v.value===null?'—':Number(v.value).toLocaleString(lang==='de'?'de-DE':'en-US',{maximumFractionDigits:3})+(unit?' '+unit:'');
 const state=v.status==='ok'?'current':v.status==='stale'?'stale':'unknown';
 const age=v.age_ms===null?'':(' · '+t('age',{s:Math.round(v.age_ms/1000)}));
 return '<tr><td>'+esc(l[lang==='de'?0:1])+'</td><td class="num">'+esc(value)+'</td><td class="'+(state==='current'?'state-good':'state-bad')+'">'+esc(t(state)+age)+'</td></tr>';
}).join('');

return '<article class="card"><h3>'+esc(names.get(d.slave_id)||('Slave '+d.slave_id))+'</h3><p class="sub">'+esc(t('slaveid'))+' '+d.slave_id+'</p><div class="table-scroll"><table><thead><tr><th>'+esc(t('livevalues'))+'</th><th class="num">Value</th><th>Status</th></tr></thead><tbody>'+fields+'</tbody></table></div></article>'
}).join('');
}
function rowInputs(row){return [row.querySelector('input.name').value.trim(),row.querySelector('input.slave').value,row.querySelector('select.type').value]}
function rowDirty(row){return JSON.stringify(rowInputs(row))!==row.dataset.original}
function anyConfigDirty(){return Array.from($('cfg-rows').querySelectorAll('tr')).some(rowDirty)}
$('cfg-rows').addEventListener('input',e=>{const row=e.target.closest('tr');if(!row)return;row.classList.toggle('is-dirty',rowDirty(row));row.querySelector('.save').disabled=!rowDirty(row)});
$('cfg-rows').addEventListener('change',e=>{const row=e.target.closest('tr');if(!row)return;row.classList.toggle('is-dirty',rowDirty(row));row.querySelector('.save').disabled=!rowDirty(row)});
function renderSettings(cfg){
configRev=cfg.revision;
$('cfg-info').textContent=t('configStatus',{rev:cfg.revision,n:cfg.active_count,max:cfg.max_devices});
$('cfg-rows').innerHTML=cfg.devices.map(d=>'<tr data-slot="'+d.slot+'"><td>'+d.slot+'</td>'+
'<td><input class="name" maxlength="39" value="'+esc(d.name)+'" aria-label="'+esc(t('name'))+'"></td>'+
'<td><input class="slave" type="number" min="1" max="247" value="'+d.slave_id+'"></td>'+
'<td><select class="type"><option value="ws" '+(d.driver_type==='ws100_1943'?'selected':'')+'>WS100-1943</option><option value="dac" '+(d.driver_type!=='ws100_1943'?'selected':'')+'>DAC1100 V2</option></select></td>'+
'<td><div class="buttons"><button type="button" class="save" disabled title="'+esc(t('saveHint'))+'" aria-label="'+esc(t('saveRow'))+' '+esc(d.name)+'" data-slot="'+d.slot+'">'+iconButton('save',t('saveRow'))+'</button><button type="button" class="delete danger" aria-label="'+esc(t('delete'))+' '+esc(d.name)+'" data-slot="'+d.slot+'">'+iconButton('delete',t('delete'))+'</button></div></td></tr>').join('');
$('cfg-rows').querySelectorAll('tr').forEach(row=>{
 row.dataset.original=JSON.stringify(rowInputs(row));
});
}
function render(data){const [dev,m,c]=data;
setStatus('live',t(m.polling?'online':'paused'),t('onlineSub',{s:Math.round(m.uptime_ms/1000),n:c.active_count}));
renderMeters(dev,m);
if(configRev!==c.revision&&!anyConfigDirty()&&!$('cfg-rows').contains(document.activeElement))renderSettings(c);
}
let tickBusy=false,lastInventoryAt=0,measurementFailures=0;
async function tick(){
 if(tickBusy)return;
 tickBusy=true;
 try{
  // Measurements are the connection heartbeat. Config/device requests are
  // optional maintenance reads; a failure there must not mark live data offline.
  const measurement=await getJSON('/api/v1/measurements');
  measurementFailures=0;
  let devices=last?last[0]:null,config=last?last[2]:null;
  const now=Date.now();
  if(!devices||!config||configRev<0||now-lastInventoryAt>=60000){
   lastInventoryAt=now;
   const results=await Promise.allSettled([
    getJSON('/api/v1/devices'),getJSON('/api/v1/config')
   ]);
   if(results[0].status==='fulfilled')devices=results[0].value;
   if(results[1].status==='fulfilled')config=results[1].value;
  }
  last=[devices,measurement,config];
  if(devices&&config)render(last);
  else setStatus('stale',t('waiting'),t('offlineSub',{reason:'meter inventory loading'}));
 }catch(e){
  measurementFailures++;
  // One slow mobile/Wi-Fi request must not claim the gateway is disconnected.
  if(measurementFailures>=3||!last||!last[1])
   setStatus('offline',t('offline'),t('offlineSub',{reason:e.message}));
  else setStatus('stale',t('waiting'),t('offlineSub',{reason:e.message}));
 }finally{tickBusy=false}
}

function mdInline(input){
 let x=esc(input);
 const tick=String.fromCharCode(96);
 x=x.replace(new RegExp(tick+'([^'+tick+']+)'+tick,'g'),(_m,a)=>'<code>'+a+'</code>');
 x=x.replace(/\*\*([^*]+)\*\*/g,'<strong>$1</strong>');
 x=x.replace(/\[([^\]]+)\]\((https?:\/\/[^)\s]+|\/[^)\s]+)\)/g,(_m,label,url)=>
   '<a href="'+esc(url)+'" target="_blank" rel="noopener noreferrer">'+label+'</a>');
 return x;
}
function renderMarkdown(raw){
 const lines=raw.replace(/\r/g,'').split('\n');
 let out=[],inCode=false,code=[],list=false,table=false;
 const closeList=()=>{if(list){out.push('</ul>');list=false}};
 const closeTable=()=>{if(table){out.push('</tbody></table></div>');table=false}};
 const row=ln=>'<tr>'+ln.trim().replace(/^\||\|$/g,'').split('|').map(v=>'<td>'+mdInline(v.trim())+'</td>').join('')+'</tr>';
 for(let i=0;i<lines.length;i++){
  const ln=lines[i],trim=ln.trim();
  if(trim.startsWith(String.fromCharCode(96,96,96))){closeList();closeTable();if(inCode){out.push('<pre><code>'+esc(code.join('\n'))+'</code></pre>');code=[];inCode=false}else inCode=true;continue}
  if(inCode){code.push(ln);continue}
  if(!trim){closeList();closeTable();continue}
  if(/^\|.+\|$/.test(trim)){
   if(/^\|[\s:|-]+\|$/.test(trim))continue;
   closeList();
   if(!table){out.push('<div class="table-scroll"><table><tbody>');table=true}
   out.push(row(trim));continue
  }
  closeTable();
  const heading=trim.match(/^(#{1,3})\s+(.+)$/);
  if(heading){closeList();const level=heading[1].length;out.push('<h'+level+'>'+mdInline(heading[2])+'</h'+level+'>');continue}
  if(/^[-*]\s+/.test(trim)){if(!list){out.push('<ul>');list=true}out.push('<li>'+mdInline(trim.slice(2))+'</li>');continue}
  closeList();
  out.push('<p>'+mdInline(trim)+'</p>');
 }
 closeList();closeTable();if(inCode)out.push('<pre><code>'+esc(code.join('\n'))+'</code></pre>');
 return out.join('\n');
}
async function fetchDocs(){
 if($('api-md').dataset.loaded)return;
 try{
  const r=await fetch('/api/v1/docs.md',{cache:'no-store',signal:AbortSignal.timeout(6500)});
  if(!r.ok)throw Error('HTTP '+r.status);
  $('api-md').innerHTML=renderMarkdown(await r.text());
  $('api-md').dataset.loaded='1';
 }catch(e){$('api-md').textContent=t('failed',{message:e.message})}
}

function validate(id,name){if(!name||new TextEncoder().encode(name).length>=40)throw Error(t('invalidName'));if(!Number.isInteger(Number(id))||Number(id)<1||Number(id)>247)throw Error(t('invalidId'))}
async function postConfig(parts){const r=await fetch('/api/v1/config',{method:'POST',headers:{'Content-Type':'text/plain; charset=UTF-8','X-Local-Config':'1'},body:parts.join('\n'),cache:'no-store',signal:AbortSignal.timeout(7000)});const result=await r.json();if(!r.ok||!result.ok)throw Error(result.error||('HTTP '+r.status));return result}
function askDelete(name,id){return new Promise(resolve=>{modalResolve=resolve;$('modal-description').textContent=t('deleteQuestion')+' “'+name+'” (Slave-ID '+id+')';$('delete-modal').hidden=false;$('modal-cancel').focus()})}
function closeModal(yes){$('delete-modal').hidden=true;if(modalResolve){const resolve=modalResolve;modalResolve=null;resolve(yes)}}
$('modal-cancel').addEventListener('click',()=>closeModal(false));$('modal-confirm').addEventListener('click',()=>closeModal(true));
$('delete-modal').addEventListener('click',e=>{if(e.target===$('delete-modal'))closeModal(false)});
document.addEventListener('keydown',e=>{if(e.key==='Escape'&&!$('delete-modal').hidden)closeModal(false)});
$('cfg-rows').addEventListener('click',async e=>{
const btn=e.target.closest('button');if(!btn||working)return;
const row=btn.closest('tr'),slot=btn.dataset.slot,id=row.querySelector('input.slave').value,name=row.querySelector('input.name').value.trim(),type=row.querySelector('select.type').value;
try{
let op;
if(btn.classList.contains('delete')){if(!await askDelete(name,id))return;op=['delete',slot]}
else if(btn.classList.contains('save')){validate(id,name);op=['update',slot,id,type,name]}else return;
working=true;btn.disabled=true;$('message').textContent=t('waiting');const result=await postConfig(op);
$('message').textContent=t(op[0]==='delete'?'deleted':'saved',{rev:result.revision});configRev=-1;await tick();
}catch(err){$('message').textContent=t('failed',{message:err.message})}finally{working=false;btn.disabled=false}});
$('add-btn').addEventListener('click',async()=>{if(working)return;
const btn=$('add-btn'),id=$('new-slave').value,name=$('new-name').value.trim(),type=$('new-type').value;
try{validate(id,name);working=true;btn.disabled=true;$('message').textContent=t('waiting');
const result=await postConfig(['add',id,type,name]);$('message').textContent=t('added',{rev:result.revision});$('new-name').value='';configRev=-1;await tick();
}catch(e){$('message').textContent=t('failed',{message:e.message})}finally{working=false;btn.disabled=false}});
$('cfg-refresh').addEventListener('click',async()=>{
 if(working)return;
 if(anyConfigDirty()&&!confirm(t('configReloadConfirm')))return;
 const btn=$('cfg-refresh');btn.disabled=true;
 try{
  const c=await getJSON('/api/v1/config');
  renderSettings(c);
  $('message').textContent=t('configReloaded');
 }catch(e){$('message').textContent=t('failed',{message:e.message})}
 finally{btn.disabled=false}
});
let netSnapshot=null;
function syncNetMode(){
 const enabled=$('net-mode').value==='static';
 ['net-ip','net-mask','net-gateway','net-dns'].forEach(id=>$(id).disabled=!enabled);
}
$('net-mode').addEventListener('change',syncNetMode);
async function loadNetwork(){
 try{
  const c=await getJSON('/api/v1/network');
  netSnapshot=c;
  $('net-mode').value=c.mode;
  $('net-mac').textContent=c.mac;
  $('net-current').textContent=c.ip;
  $('net-led').textContent=t('netled',{state:c.led_mode});
  $('net-ip').value=c.ip;
  $('net-mask').value=c.mask;
  $('net-gateway').value=c.gateway;
  $('net-dns').value=c.dns;
  syncNetMode();
 }catch(e){$('net-message').textContent=t('neterror',{reason:e.message})}
}
$('net-reset').addEventListener('click',()=>{$('net-message').textContent='';loadNetwork()});
function validIp(text){
 const a=text.split('.');
 return a.length===4 && a.every(x=>/^(0|[1-9]\d{0,2})$/.test(x)&&Number(x)<=255);
}
$('net-save').addEventListener('click',async()=>{
 const b=$('net-save'),mode=$('net-mode').value;
 let parts=['dhcp'];
 if(mode==='static'){
  const ip=$('net-ip').value.trim(),mask=$('net-mask').value.trim();
  const gw=$('net-gateway').value.trim(),dns=$('net-dns').value.trim();
  if(![ip,mask,gw,dns].every(validIp)){
    $('net-message').textContent=t('neterror',{reason:'IPv4-Adresse / IPv4 address'});return;
  }
  parts=['static',ip,mask,gw,dns];
 }
 // If IP changes the response must still be sent on the old connection.
 b.disabled=true;$('net-message').textContent=t('waiting');
 try{
  const r=await fetch('/api/v1/network',{method:'POST',
    headers:{'Content-Type':'text/plain; charset=UTF-8','X-Local-Config':'1'},
    body:parts.join('\n'),cache:'no-store',signal:AbortSignal.timeout(7000)});
  const d=await r.json();if(!r.ok||!d.ok)throw Error(d.error||('HTTP '+r.status));
  const destination=mode==='static'?$(
    'net-ip').value.trim():location.host;
  $('net-message').textContent=t('netsaved',{url:'http://'+destination+'/'});
  if(mode==='static'){
    const a=document.createElement('a');a.href='http://'+destination+'/';a.textContent='http://'+destination+'/';a.target='_blank';a.rel='noopener';
    $('net-message').append(' ',a);
  }
  // The pending restart occurs ~2 seconds after this response.
 }catch(e){$('net-message').textContent=t('neterror',{reason:e.message})}
 finally{b.disabled=false}
});

const FW_REPO='dayaftereh/energy-meter-ha-fu';
const FW_API='https://api.github.com/repos/'+FW_REPO+'/releases/latest';
const FW_MAX_BYTES=1966080+256;
const FW_MIN_BYTES=16384+256;
let fwInfo=null,fwOta=null,fwRelease=null,fwBusy=false;
function fwMessage(value){$('fw-message').textContent=value}
function fwSetInstalled(data){
  fwInfo=data;
  $('fw-installed').textContent=(data&&data.firmware)||'—';
}
function fwSetOta(data){
  fwOta=data;
  $('fw-state').textContent=data?(data.ota_supported?String(data.state||'idle'):'not supported'):'unavailable';
  fwSelection();
}
function fwSelection(){
  const f=$('fw-file').files[0];
  const ok=!!f&&f.name.toLowerCase().endsWith('.ota')&&f.size>=FW_MIN_BYTES&&f.size<=FW_MAX_BYTES;
  $('fw-upload').disabled=fwBusy||!ok||!fwOta||!fwOta.ota_supported||fwOta.mode!=='signed_rsa2048_pkcs1_sha256';
}
async function refreshFirmware(){
  try{
    const responses=await Promise.all([getJSON('/api/v1/info'),getJSON('/api/v1/ota')]);
    fwSetInstalled(responses[0]);fwSetOta(responses[1]);
  }catch(e){fwSetOta(null);fwMessage((lang==='de'?'Gerätedaten nicht verfügbar: ':'Device status unavailable: ')+e.message)}
}
const fwSemver=s=>{
  const m=/^v?(\d+)\.(\d+)\.(\d+)$/.exec(s||'');
  return m?m.slice(1).map(Number):null;
};
function fwIsNewer(latest,installed){
  const a=fwSemver(latest),b=fwSemver(installed);
  if(!a||!b)return false;
  for(let i=0;i<3;i++){if(a[i]!==b[i])return a[i]>b[i]}
  return false;
}
async function checkFirmwareRelease(){
  const btn=$('fw-check');btn.disabled=true;fwMessage('');
  try{
    await refreshFirmware();
    const r=await fetch(FW_API,{cache:'no-store',headers:{Accept:'application/vnd.github+json'},signal:AbortSignal.timeout(10000)});
    if(r.status===404){fwRelease=null;$('fw-release-link').href='https://github.com/'+FW_REPO+'/releases';$('fw-release').textContent=lang==='de'?'Kein stabiler Release':'No stable release';return}
    if(!r.ok)throw Error('GitHub HTTP '+r.status);
    const d=await r.json(),tag=String(d.tag_name||'');
    if(d.draft||d.prerelease||!fwSemver(tag))throw Error('No stable signed firmware release');
    const assets=(d.assets||[]).filter(a=>new RegExp('^energy-meter-ha-fu-v\\d+\\.\\d+\\.\\d+-ota\\.ota$').test(a.name||''));
    const matches=assets.filter(a=>a.name==='energy-meter-ha-fu-'+tag+'-ota.ota'&&
      a.size>=FW_MIN_BYTES&&a.size<=FW_MAX_BYTES&&
      String(a.browser_download_url||'').startsWith('https://github.com/'+FW_REPO+'/releases/download/'+tag+'/'));
    if(matches.length!==1)throw Error('No unique signed OTA package available');
    fwRelease=matches[0];
    const current=fwInfo&&String(fwInfo.firmware||'').match(/^EM-HA-FU-(\d+\.\d+\.\d+)(?:-ota)?$/);
    const newer=fwIsNewer(tag,current?current[1]:null);
    $('fw-release').textContent=tag+(current?(newer?(lang==='de'?' (Update verfügbar)':' (update available)'):(lang==='de'?' (aktuell/älter)':' (current/older)')):'');
    $('fw-release-link').href=fwRelease.browser_download_url;
  }catch(e){
    fwRelease=null;$('fw-release').textContent=lang==='de'?'Prüfung nicht verfügbar':'Check unavailable';
    fwMessage((lang==='de'?'GitHub-Prüfung fehlgeschlagen: ':'GitHub check failed: ')+e.message+
      (lang==='de'?' — Releases-Link manuell öffnen.':' — Open releases manually.'));
    $('fw-release-link').href='https://github.com/'+FW_REPO+'/releases';
  }finally{btn.disabled=false}
}
$('fw-check').addEventListener('click',checkFirmwareRelease);
$('fw-file').addEventListener('change',fwSelection);
$('fw-upload').addEventListener('click',async()=>{
  if(fwBusy)return;
  const f=$('fw-file').files[0];
  if(!f||!f.name.toLowerCase().endsWith('.ota')||f.size<FW_MIN_BYTES||f.size>FW_MAX_BYTES){
    fwMessage(lang==='de'?'Ungültige signierte .ota-Datei.':'Invalid signed .ota file.');return;
  }
  if(!fwOta||fwOta.mode!=='signed_rsa2048_pkcs1_sha256'||!fwOta.ota_supported){
    fwMessage(lang==='de'?'Signiertes OTA auf diesem Gerät nicht verfügbar.':'Signed OTA not available on this device.');return;
  }
  const warning=lang==='de'
    ?'Das Gerät wird nach erfolgreicher Signaturprüfung neu gestartet. Ein fehlerhaftes, signiertes Image kann USB-Recovery erfordern. Ist USB-Recovery verfügbar und möchtest du dieses OTA-Paket wirklich installieren?'
    :'The device reboots after signature validation. A validly signed bad image may require USB recovery. Is USB recovery available, and do you want to install this OTA?';
  if(!confirm(warning))return;
  fwBusy=true;fwSelection();fwMessage(lang==='de'?'Signiertes Paket wird übertragen …':'Uploading signed firmware …');
  try{
    const buffer=await f.arrayBuffer();
    const r=await fetch('/api/v1/ota',{method:'POST',
      headers:{'Content-Type':'application/octet-stream','X-OTA-Board':'energy-meter-ha-fu/rp2040-w5500'},
      body:buffer,cache:'no-store'});
    const result=await r.json();
    if(!r.ok||result.ok!==true)throw Error(result.error||('HTTP '+r.status));
    fwMessage(lang==='de'?'Signatur akzeptiert. Neustart läuft; danach die Firmwareversion erneut prüfen.':'Signature accepted. Device restarting; verify installed firmware version afterwards.');
    setTimeout(refreshFirmware,10000);
  }catch(e){fwMessage((lang==='de'?'Update nicht installiert: ':'Update not installed: ')+e.message)}
  finally{fwBusy=false;fwSelection()}
});

translate();tick();setInterval(tick,10000);
document.addEventListener('visibilitychange',()=>{if(!document.hidden){lastInventoryAt=0;tick()}});
window.addEventListener('pageshow',()=>{lastInventoryAt=0;tick()});
</script>
</body></html>)html";
#if defined(ENERGY_METER_OTA_LAB)
#include "ota_http.h"
#endif
static void http_service(){
  EthernetClient c=server.available();
  if(!c)return;
  char req[112]={0};size_t n=0;uint32_t t=millis();
  // Bounded first-line read. Drop/close slow and malformed HTTP clients.
  while(c.connected() && uint32_t(millis()-t)<120 && n<sizeof(req)-1){
    if(c.available()){char ch=c.read();if(ch=='\n')break;if(ch!='\r')req[n++]=ch;}
    else delay(1);
  }
  if(!n){c.stop();return;}
#if defined(ENERGY_METER_OTA_LAB)
  if(!strcmp(req,"POST /api/v1/ota HTTP/1.1")){ota_handle_post(c);return;}
  if(!strcmp(req,"GET /api/v1/ota HTTP/1.1")){ota_get_status(c);return;}
#endif
  bool get=strncmp(req,"GET ",4)==0;
  bool post_network=strncmp(req,"POST /api/v1/network ",21)==0;
  bool post=strncmp(req,"POST /api/v1/config ",20)==0 || post_network;
  if(post){
    // Consume a bounded number of headers. No chunked uploads.
    size_t body_len=0;unsigned header_bytes=0;bool header_end=false;
    bool local_header=false,origin_ok=true;
    while(c.connected() && uint32_t(millis()-t)<800 && header_bytes<1024){
      char header[144]={0};size_t hn=0;
      while(c.connected() && uint32_t(millis()-t)<800 && hn<sizeof(header)-1){
        if(!c.available()){delay(1);continue;}
        char ch=c.read();header_bytes++;
        if(ch=='\n')break;
        if(ch!='\r')header[hn++]=ch;
      }
      if(!hn){header_end=true;break;}
      if(!strncasecmp(header,"X-Local-Config:",15)){
        const char* v=header+15;while(*v==' ')v++;
        local_header=strcmp(v,"1")==0;
      }
      if(!strncasecmp(header,"Origin:",7)){
        const char* origin=header+7;while(*origin==' ')origin++;
        char expect[64]={0};
        IPAddress ip=Ethernet.localIP();
        snprintf(expect,sizeof(expect),"http://%u.%u.%u.%u",ip[0],ip[1],ip[2],ip[3]);
        if(strcmp(origin,expect))origin_ok=false;
      }
      if(!strncasecmp(header,"Content-Length:",15)){
        const char* p=header+15;while(*p==' ')p++;
        char* end=nullptr;unsigned long v=strtoul(p,&end,10);
        if(!end||*end||v>180){body_len=0;break;}body_len=v;
      }
    }
    if(!header_end||!body_len||!local_header||!origin_ok){
      c.println("HTTP/1.1 403 Forbidden");c.println("Content-Type: application/json");
      c.println("Connection: close");c.println();c.println("{\"ok\":false,\"error\":\"request_rejected\"}");
      c.stop();return;
    }
    char body[181]={0};size_t bn=0;uint32_t bt=millis();
    while(c.connected() && bn<body_len && uint32_t(millis()-bt)<900){
      if(c.available())body[bn++]=char(c.read());else delay(1);
    }
    if(bn!=body_len){http_headers(c,"application/json",405);c.println("{\"ok\":false,\"error\":\"short_body\"}");c.stop();return;}
    const char* problem=post_network?web_update_network(body):web_update_config(body);
    if(problem){
      c.println("HTTP/1.1 403 Forbidden");c.println("Content-Type: application/json; charset=utf-8");
      c.println("Cache-Control: no-store");c.println("Connection: close");c.println();
      c.print("{\"ok\":false,\"error\":\"");c.print(problem);c.println("\"}");
    }else{
      http_headers(c,"application/json; charset=utf-8");
      c.print("{\"ok\":true,\"revision\":");c.print(config_revision);c.println("}");
    }
    c.flush();c.stop();return;
  }
  if(!get){http_headers(c,"text/plain",405);c.println("Local config POST only");c.stop();return;}
  const char* route=req+4;
  if(strncmp(route,"/api/v1/measurements ",21)==0){http_headers(c,"application/json; charset=utf-8");json_measurements(c);}
  else if(strncmp(route,"/api/v1/config ",15)==0){
    http_headers(c,"application/json; charset=utf-8");
    c.print("{\"schema_version\":3,\"revision\":");c.print(config_revision);
    c.print(",\"read_only\":false,\"requires_usb_unlock\":false,\"max_devices\":");c.print(CONFIG_SLOTS);
    c.print(",\"active_count\":");c.print(active_device_count());c.print(",\"devices\":");
    json_devices_array(c);
    c.println("}");
  }
  else if(strncmp(route,"/api/v1/devices ",16)==0){http_headers(c,"application/json; charset=utf-8");json_devices(c);}
  else if(strncmp(route,"/api/v1/network ",16)==0){
    http_headers(c,"application/json; charset=utf-8");
    c.print("{\"mode\":\"");c.print(net_settings.mode?"static":"dhcp");
    c.print("\",\"mac\":\"");c.print(mac_text);
    c.print("\",\"ip\":\"");c.print(Ethernet.localIP());
    c.print("\",\"mask\":\"");c.print(Ethernet.subnetMask());
    c.print("\",\"gateway\":\"");c.print(Ethernet.gatewayIP());
    c.print("\",\"dns\":\"");c.print(Ethernet.dnsServerIP());
    c.print("\",\"link\":\"");c.print((phy&1)?"up":"down");
    c.print("\",\"connected\":");c.print(net_ok?"true":"false");
    c.print(",\"dhcp_ok\":");c.print((!net_settings.mode&&net_ok)?"true":"false");
    c.print(",\"config_revision\":");c.print(config_revision);
    c.print(",\"led_mode\":\"");c.print(led_mode_name());
    c.println("\"}");
  }
  else if(strncmp(route,"/api/v1/info ",13)==0){
    http_headers(c,"application/json; charset=utf-8");
    c.print("{\"api_version\":1,\"firmware\":\"");c.print(marker);c.print("\",\"uptime_ms\":");c.print(millis());
    c.print(",\"polling\":");c.print(polling_enabled?"true":"false");
    c.print(",\"ip\":\"");c.print(Ethernet.localIP());c.println("\"}");
  }
  else if(strncmp(route,"/api/v1/docs.md ",16)==0){
    // Published Markdown is served as a real machine-readable artifact.
    const size_t total=strlen(api_docs);
    c.println("HTTP/1.1 200 OK");
    c.println("Content-Type: text/markdown; charset=utf-8");
    c.print("Content-Length: ");c.println(total);
    c.println("Content-Disposition: inline; filename=\"energy-meter-ha-fu-api.md\"");
    c.println("Cache-Control: no-store");
    c.println("Connection: close");
    c.println("X-Content-Type-Options: nosniff");
    c.println();
    for(size_t offset=0;offset<total;offset+=512){
      size_t n=total-offset;if(n>512)n=512;
      if(c.write(reinterpret_cast<const uint8_t*>(api_docs)+offset,n)!=n){
        Serial.println("HTTP_ERR MD_SHORT_WRITE");break;
      }
      c.flush();
    }
    c.flush();
  }
  else if(strncmp(route,"/ ",2)==0 || strncmp(route,"/index.html ",12)==0){
    // W5500 default TCP TX buffer is 2048 bytes. Stream in bounded chunks.
    const size_t total=strlen(webpage);
    c.println("HTTP/1.1 200 OK");
    c.println("Content-Type: text/html; charset=utf-8");
    c.print("Content-Length: ");c.println(total);
    c.println("Connection: close");
    c.println("Cache-Control: no-store");
    c.println("X-Content-Type-Options: nosniff");
    c.println();
    for(size_t offset=0;offset<total;offset+=512){
      size_t n=total-offset;if(n>512)n=512;
      if(c.write(reinterpret_cast<const uint8_t*>(webpage)+offset,n)!=n){
        Serial.println("HTTP_ERR HTML_SHORT_WRITE");break;
      }
      c.flush();
    }
    c.flush();
  }
  else{http_headers(c,"text/plain",404);c.println("Not found");}
  c.stop();
}

// Compact WS100 FC03 groups: 0x0100..0x0105 and 0x0106..0x010B
// (six registers each), plus two independent energy counter reads.
// The shorter blocks are compared on real hardware against a 12-register block.
static void poll_tick(){
  if(!polling_enabled || current_role!=Role::MASTER || int32_t(millis()-next_poll_at)<0)return;
  // WS100: 4 groups. DAC V2 candidate: four FC04 groups (16+16+2+4
  // registers). No 32-word read: real DAC devices did not answer it.
  constexpr unsigned slots=CONFIG_SLOTS*4;
  for(unsigned step=0;step<slots;step++){
    unsigned idx=(scheduler_cursor+step)%slots;
    unsigned d=idx/4,group=idx%4;
    DeviceCache& dev=devices[d];
    if(!dev.id)continue;
    if(dev.offline_until_ms && int32_t(millis()-dev.offline_until_ms)<0)continue;
    unsigned first=dev.ws100?(group==0?0:group==1?3:group==2?7:8):
               (group==0?0:group==1?3:group==2?6:7);
    unsigned last=dev.ws100?(group==0?3:group==1?7:first+1):
              (group==0?3:group==1?6:group==2?7:9);
    Reading& deadline=dev.readings[first];
    if(int32_t(millis()-deadline.next_due_ms)<0)continue;
    scheduler_cursor=(idx+1)%slots;
    uint16_t addr=dev.ws100?(group==0?0x100:group==1?0x106:meters::ws100[first].address):
                    (group==0?0x0000:group==1?0x0010:group==2?0x0030:0x0500);
    uint8_t count=dev.ws100?(group<=1?6:2):
                 (group<=1?16:group==2?2:4);
    uint8_t q[8]={dev.id,uint8_t(dev.ws100?3:4),uint8_t(addr>>8),uint8_t(addr),0,count,0,0};
    append_crc(q,6);
    uint8_t block[32]={0};
    bool ok=master_request(q,sizeof(q),false,count,nullptr,nullptr,true,block);
    uint32_t now=millis();
    if(ok){
      bool values_ok=true;
      double values[4]={0};
      for(unsigned f=first;f<last;f++){
        const meters::Field& field=dev.ws100?meters::ws100[f]:dac_candidates[f];
        unsigned offset=2*(field.address-addr);
        if(offset+field.words*2>count*2){values_ok=false;break;}
        values[f-first]=meters::decode(field,block+offset);
        if(!isfinite(values[f-first])){values_ok=false;break;}
      }
      ok=values_ok;
      if(ok){
        for(unsigned f=first;f<last;f++){
          Reading& reading=dev.readings[f];
          reading.value=values[f-first];reading.last_ok_ms=now;reading.valid=true;
          reading.ok_count++;reading.next_due_ms=now+field_interval_ms(f,dev.ws100);
        }
        dev.successes++;poll_ok++;rtu_last_good_ms=now;rtu_good_count++;
        dev.consecutive_failures=0;dev.offline_until_ms=0;
      }
    }
    if(!ok){
      for(unsigned f=first;f<last;f++){
        Reading& reading=dev.readings[f];
        reading.error_count++;reading.next_due_ms=now+POLL_INTERVAL_MS;
      }
      dev.failures++;poll_fail++;rtu_last_fail_ms=now;
      if(dev.consecutive_failures<255)dev.consecutive_failures++;
      const uint32_t backoff_ms=dev.consecutive_failures>=3?60000u:dev.consecutive_failures==2?30000u:10000u;
      dev.offline_until_ms=now+backoff_ms;
    }
    next_poll_at=now+RTU_MIN_REQUEST_GAP_MS;
    return;
  }
  next_poll_at=millis()+10;
}

static uint8_t hexval(char c){
  if(c>='0'&&c<='9')return uint8_t(c-'0');
  if(c>='a'&&c<='f')return uint8_t(c-'a'+10);
  if(c>='A'&&c<='F')return uint8_t(c-'A'+10);
  return 255;
}
static void rtu_echo(const char* hex) {
  if(current_role!=Role::MASTER){Serial.println("ERR ROLE_NOT_MASTER");return;}
  size_t chars=strlen(hex);
  if(!chars || chars>64 || (chars&1)){Serial.println("ERR echo expects 2..64 even hex digits");return;}
  uint8_t q[80]={SLAVE_UNIT,0x41,0};
  size_t n=chars/2;
  for(size_t i=0;i<n;i++){
    uint8_t a=hexval(hex[2*i]),b=hexval(hex[2*i+1]);
    if(a>15||b>15){Serial.println("ERR nonhex");return;}
    q[3+i]=uint8_t((a<<4)|b);
  }
  q[2]=uint8_t(n);append_crc(q,3+n);
  master_request(q,n+5,true,0);
}
static void process_slave_frame(){
  if(!crc_valid(frame,frame_len)){invalid_rtu++;slave_ignored_count++;return;}
  valid_rtu++;slave_rx_count++;
  if(frame[0]!=SLAVE_UNIT){slave_ignored_count++;return;}
  if(slave_pending){slave_ignored_count++;return;}
  size_t out=0;
  if(frame[1]==0x41 && frame_len>=6 && frame[2]>=1 && size_t(frame[2])+5==frame_len){
    memcpy(slave_reply,frame,frame_len);
    out=frame_len;
  }else if(frame[1]==3 && frame_len==8){
    unsigned start=(unsigned(frame[2])<<8)|frame[3];
    unsigned count=(unsigned(frame[4])<<8)|frame[5];
    if(count==0||count>16||start+count>16){
      slave_reply[0]=SLAVE_UNIT;slave_reply[1]=0x83;slave_reply[2]=2;
      append_crc(slave_reply,3);out=5;
    }else{
      slave_reply[0]=SLAVE_UNIT;slave_reply[1]=3;slave_reply[2]=uint8_t(count*2);
      for(unsigned i=0;i<count;i++){
        unsigned a=start+i;
        uint16_t v= a==0?0x2040:a==1?0x0658:a==2?0x0200:a==3?SLAVE_UNIT:
          a==4?uint16_t(millis()/1000):a==5?uint16_t(slave_rx_count):
          a==6?uint16_t(valid_rtu):a==7?uint16_t(invalid_rtu):
          uint16_t(0xA500|a);
        slave_reply[3+2*i]=uint8_t(v>>8);slave_reply[4+2*i]=uint8_t(v);
      }
      append_crc(slave_reply,3+count*2);out=5+count*2;
    }
  }else{slave_ignored_count++;return;}
  slave_reply_len=out;slave_due_ms=millis()+SLAVE_RESPONSE_DELAY_MS;
  slave_pending=true;
  Serial.print("SLAVE_RX_ACCEPTED ");hexbytes(frame,frame_len);
  Serial.print(" DELAY_MS=");Serial.println(SLAVE_RESPONSE_DELAY_MS);
}
static void passive_rx(){
  while(uart_is_readable(uart1)){
    uint8_t b=uart_getc(uart1);rx_bytes++;
    if(frame_len<sizeof(frame))frame[frame_len++]=b;
    frame_last=micros();
  }
  if(frame_len && uint32_t(micros()-frame_last)>4500){
    if(current_role==Role::SLAVE)process_slave_frame();
    else {
      bool ok=crc_valid(frame,frame_len);
      if(ok)valid_rtu++;else invalid_rtu++;
      Serial.print("RS485_RX_UNSOLICITED CRC=");Serial.print(ok?"PASS":"BAD");
      Serial.print(" DATA=");hexbytes(frame,frame_len);Serial.println();
    }
    frame_len=0;
  }
  if(current_role==Role::SLAVE && slave_pending && int32_t(millis()-slave_due_ms)>=0){
    rs485_send(slave_reply,slave_reply_len);slave_tx_count++;
    Serial.print("SLAVE_TX ");hexbytes(slave_reply,slave_reply_len);Serial.println();
    slave_pending=false;
  }
}
static void set_role(Role r){
  if(slave_pending){Serial.println("ERR SLAVE_REPLY_PENDING");return;}
  digitalWrite(DIR_PIN,LOW);
  uart_tx_wait_blocking(uart1);
  while(uart_is_readable(uart1))uart_getc(uart1);
  frame_len=0;slave_reply_len=0;slave_pending=false;
  current_role=r;if(r!=Role::MASTER)polling_enabled=false;led_on=false;digitalWrite(LED_N,HIGH);
  Serial.print("ROLE_SET ");Serial.println(role_name());
}
static void probe_drive(bool level){
  digitalWrite(DIR_PIN,LOW);
  uart_tx_wait_blocking(uart1);
  gpio_set_function(TX_PIN,GPIO_FUNC_SIO);
  gpio_put(TX_PIN,level);gpio_set_dir(TX_PIN,GPIO_OUT);
  digitalWrite(DIR_PIN,HIGH);
  delay(10);
  unsigned txhi=0,txlo=0,dehi=0,delo=0;
  for(unsigned i=0;i<280;i++){
    if(gpio_get(TX_PIN))txhi++;else txlo++;
    if(gpio_get(DIR_PIN))dehi++;else delo++;
    delay(1);
  }
  digitalWrite(DIR_PIN,LOW);
  Serial.printf("PROBE_PAD requested=%u TX_HIGH=%u TX_LOW=%u DIR_HIGH=%u DIR_LOW=%u\n",unsigned(level),txhi,txlo,dehi,delo);
  gpio_set_function(TX_PIN,GPIO_FUNC_UART);
  Serial.println(level?"PROBE_TX HIGH DONE":"PROBE_TX LOW DONE");
}
static void probe_sample(){
  unsigned hi=0,lo=0,edges=0;bool last=gpio_get(RX_PIN);
  uint32_t t=millis();
  while(millis()-t<1500){
    bool v=gpio_get(RX_PIN);if(v)hi++;else lo++;if(v!=last)edges++;last=v;
    delayMicroseconds(100);
  }
  Serial.printf("PROBE_RX HIGH=%u LOW=%u EDGES=%u\n",hi,lo,edges);
}
static void command(char* cmd){
  if(!strcmp(cmd,"phy mode auto")||!strcmp(cmd,"phy mode 10half")||!strcmp(cmd,"phy mode 100half")){
    // W5500 PHYCFGR: RST bit7, OPMD bit6, OPMDC bits5:3.
    // Diagnostic-only volatile PHY mode selection; normal boot remains HW auto.
    if(!spi_ok){Serial.println("ERR SPI_FAIL");return;}
    uint8_t cfg=!strcmp(cmd,"phy mode 10half")?0x40:
                !strcmp(cmd,"phy mode 100half")?0x60:0x38;
    uint8_t reset_cfg=uint8_t(cfg&~0x80);
    wwrite(0x002e,&reset_cfg,1);delay(5);
    uint8_t running_cfg=uint8_t(cfg|0x80);
    wwrite(0x002e,&running_cfg,1);delay(150);
    net_ok=false;net_attempted=false;
    phy_consecutive_up=0;phy_consecutive_down=0;phy_last_link=2;
    Serial.print("PHY_MODE ");Serial.print(cmd+9);
    Serial.print(" register=0x");Serial.println(wreg(0x002e),HEX);
    return;
  }
  if(!strcmp(cmd,"phy diag")){
    Serial.print("PHY mode=0x");Serial.print(wreg(0x002e),HEX);
    Serial.print(" up_samples=");Serial.print(phy_link_up_samples);
    Serial.print(" down_samples=");Serial.print(phy_link_down_samples);
    Serial.print(" flaps=");Serial.print(phy_flaps);
    Serial.print(" dhcp_attempts=");Serial.println(dhcp_attempts);
    return;
  }
  if(!strcmp(cmd,"cfg ab status")){config_storage_status();return;}
  if(!strcmp(cmd,"cfg list")){config_list();return;}
  if(!strncmp(cmd,"cfg set ",8)){config_set(cmd);return;}
  if(!strcmp(cmd,"cfg save")){config_save();return;}
  if(!strcmp(cmd,"diag")){diag_print();return;}
  if(!strcmp(cmd,"diag trace on")){rtu_trace=true;Serial.println("DIAG_TRACE ON");return;}
  if(!strcmp(cmd,"diag trace off")){rtu_trace=false;Serial.println("DIAG_TRACE OFF");return;}
  if(!strcmp(cmd,"diag reset")){for(auto& d:rtu_diag)d=RtuDiag();Serial.println("DIAG_RESET");return;}
  if(!strcmp(cmd,"measurements")||!strcmp(cmd,"poll status")){print_measurements();return;}
  if(!strcmp(cmd,"poll off")){boot_poll_at=0;polling_enabled=false;set_role(Role::LISTEN);return;}
  if(!strcmp(cmd,"poll on")){boot_poll_at=0;set_role(Role::MASTER);polling_enabled=true;next_poll_at=millis();return;}
  if(!strcmp(cmd,"role")){Serial.print("ROLE ");Serial.println(role_name());return;}
  if(!strcmp(cmd,"role master")){boot_poll_at=0;polling_enabled=false;set_role(Role::MASTER);return;}
  if(!strcmp(cmd,"role slave")){boot_poll_at=0;polling_enabled=false;set_role(Role::SLAVE);return;}
  if(!strcmp(cmd,"role listen")){boot_poll_at=0;polling_enabled=false;set_role(Role::LISTEN);return;}
  if(!strcmp(cmd,"probe0")){probe_drive(false);return;}
  if(!strcmp(cmd,"probe1")){probe_drive(true);return;}
  if(!strcmp(cmd,"sample")){probe_sample();return;}

  if(!strcmp(cmd,"status"))status();
  else if(!strcmp(cmd,"net"))network();
  else if(!strcmp(cmd,"net dhcp reset")){
    char rescue[]="dhcp";
    const char* err=web_update_network(rescue);
    Serial.print("NET DHCP RESET ");Serial.println(err?err:"OK");
  }
  else if(!strcmp(cmd,"boot"))reset_usb_boot(0,0);
  else if(!strcmp(cmd,"help"))Serial.println("role [master|slave|listen] | status | net | rtu_read <unit> <reg0> <count1..16> | echo <hexbytes> | probe0 | probe1 | sample | boot. Auto polling after boot; poll off|on|status, measurements, cfg list|set|save, diag, diag trace on|off, diag reset. 9600 8N1; slave unit2 1000ms reply; FC03 and diagnostic echo 0x41.");
  else if(!strncmp(cmd,"echo ",5))rtu_echo(cmd+5);
  else {unsigned a,b,c;char tail;if(sscanf(cmd,"meter_ws %u %c",&a,&tail)==1){if(current_role!=Role::MASTER || a<1 || a>247){Serial.println("ERR meter args/role");return;} for(const auto& f:meters::ws100)rtu_read(a,f.address,f.words,3,&f);Serial.println("METER_DONE");}else if(sscanf(cmd,"rtu_input %u %u %u %c",&a,&b,&c,&tail)==3)rtu_read(a,b,c,4);else if(sscanf(cmd,"rtu_read %u %u %u %c",&a,&b,&c,&tail)==3)rtu_read(a,b,c);else Serial.println("ERR unknown command; help");}
}
void setup(){
  pinMode(DIR_PIN,OUTPUT);digitalWrite(DIR_PIN,LOW);
  pinMode(LED_N,OUTPUT);digitalWrite(LED_N,HIGH);
  pinMode(VBUS_PIN,INPUT);pinMode(INT_N,INPUT);
  pinMode(CS_PIN,OUTPUT);digitalWrite(CS_PIN,HIGH);
  pinMode(RST_N,OUTPUT);digitalWrite(RST_N,LOW);
  Serial.begin(115200);
  pico_get_unique_board_id(&uid);mac[0]=0x02;for(int i=1;i<6;i++)mac[i]=uid.id[i+2];net_mac_string();
  ram_ok=ramtest();flash_id();
  SPI.setRX(MISO_PIN);SPI.setTX(MOSI_PIN);SPI.setSCK(SCLK_PIN);SPI.begin();
  delay(20);digitalWrite(RST_N,HIGH);delay(180);spi_ok=wtest();
  uart_init(uart1,RTU_BAUD);gpio_set_function(TX_PIN,GPIO_FUNC_UART);gpio_set_function(RX_PIN,GPIO_FUNC_UART);
  uart_set_format(uart1,8,1,UART_PARITY_NONE);uart_set_hw_flow(uart1,false,false);
  uart_ok=uarttest();
  const uint8_t check[]={1,3,0,0,0,10};crc_ok=crc16(check,6)==0xcdc5;
  // Blink regardless of diagnosis result, so optical LED can be checked separately.
  led_on=false;digitalWrite(LED_N,HIGH);
  boot_poll_at=millis()+2000;
  config_load();
  Serial.println(marker);status();
}
void loop(){
  led_tick();
#if defined(ENERGY_METER_OTA_LAB)
  if(ota_restart_due && int32_t(millis()-ota_restart_due)>=0){
    Serial.println("OTA COMMITTED; REBOOTING");
    Serial.flush();
    rp2040.reboot();
  }
#endif
  while(Serial.available()){
    char c=Serial.read();
    if(c=='\r'||c=='\n'){if(line_len){line[line_len]=0;command(line);line_len=0;}}
    else if(line_len<sizeof(line)-1)line[line_len++]=c;
    else line_len=0;
  }
  if(!polling_enabled && boot_poll_at && int32_t(millis()-boot_poll_at)>=0){boot_poll_at=0;set_role(Role::MASTER);polling_enabled=true;next_poll_at=millis();}
  poll_tick();
  passive_rx();
  if(spi_ok&&millis()-last_link>=1000){
    last_link=millis();
    phy=wreg(0x002e);
    uint8_t up=(phy&1)?1:0;
    if(phy_last_link!=2 && up!=phy_last_link)phy_flaps++;
    phy_last_link=up;
    if(up){
      phy_link_up_samples++;
      if(phy_consecutive_up<255)phy_consecutive_up++;
      phy_consecutive_down=0;
      // Do not attempt DHCP on a one-off PHY-UP observation.
      if(phy_consecutive_up>=3 && !net_ok &&
         (!net_attempted || uint32_t(millis()-last_net_attempt)>=(dhcp_attempts<3?10000u:60000u)))network();
    }else{
      phy_link_down_samples++;
      if(phy_consecutive_down<255)phy_consecutive_down++;
      phy_consecutive_up=0;
      // Drop stale socket/lease state only after sustained link loss.
      if(phy_consecutive_down>=5 && net_ok){
        net_ok=false;net_attempted=false;
        Serial.println("NET LINK LOST, DHCP RESET");
      }
    }
  }
  if(net_apply_at && int32_t(millis()-net_apply_at)>=0){
    net_apply_at=0;net_ok=false;net_attempted=false;
    phy_consecutive_up=3;network();
  }
  if(net_ok){if(!net_settings.mode)Ethernet.maintain();mdns.tick(Ethernet.localIP());http_service();}
  if(millis()-last_status>=2000){last_status=millis();status();}
  delay(1);
}
