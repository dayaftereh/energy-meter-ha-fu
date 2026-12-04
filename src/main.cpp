#include "meter_profiles.h"
#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>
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

static const char* marker="EM-HA-FU-1.0.1";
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
static uint8_t slave_reply[96];
static size_t slave_reply_len=0;
static uint32_t slave_due_ms=0;
static bool slave_pending=false;
static uint32_t slave_rx_count=0, slave_tx_count=0, slave_ignored_count=0;

// Active-low error LED D26 (GP19): LISTEN slow 2s, SLAVE 1Hz, MASTER 5Hz.
static uint32_t led_last_toggle=0;
static bool led_on=false;
static void led_tick(){
  const uint32_t half_period=current_role==Role::MASTER?100:current_role==Role::SLAVE?500:1000;
  const uint32_t now=millis();
  if(uint32_t(now-led_last_toggle)>=half_period){
    led_last_toggle=now;led_on=!led_on;
    digitalWrite(LED_N,led_on?LOW:HIGH);
  }
}
static EthernetServer server(TCP_PORT);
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
  Serial.print(" DHCP=");Serial.print(net_ok?"PASS":net_attempted?"NO_LEASE":"PENDING");
  Serial.print(" LINK_UP_SAMPLES=");Serial.print(phy_link_up_samples);
  Serial.print(" LINK_DOWN_SAMPLES=");Serial.print(phy_link_down_samples);
  Serial.print(" LINK_FLAPS=");Serial.print(phy_flaps);
  Serial.print(" DHCP_ATTEMPTS=");Serial.print(dhcp_attempts);
  if(net_ok){Serial.print(" IP=");Serial.print(Ethernet.localIP());Serial.print(" MASK=");Serial.print(Ethernet.subnetMask());}
  Serial.print(" UART1_INTERNAL=");Serial.print(uart_ok?"PASS":"FAIL");
  Serial.print(" MODBUS_CRC=");Serial.print(crc_ok?"PASS":"FAIL");
  Serial.print(" LED_HALF_MS=");Serial.print(current_role==Role::MASTER?100:current_role==Role::SLAVE?500:1000);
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
  Serial.print("NET DHCP START MAC=");
  for(unsigned i=0;i<6;i++){if(i)Serial.print(":");if(mac[i]<16)Serial.print("0");Serial.print(mac[i],HEX);}
  Serial.println();
  net_attempted=true;last_net_attempt=millis();dhcp_attempts++;
  Ethernet.init(CS_PIN);
  net_ok=Ethernet.begin(mac,2200,800)==1;
  if(net_ok){server.begin();Serial.print("NET DHCP PASS IP=");Serial.print(Ethernet.localIP());Serial.print(" TCP_PORT=");Serial.println(TCP_PORT);}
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
static constexpr uint16_t CONFIG_SCHEMA=2;
struct SavedDevice {uint8_t slave;uint8_t type;char name[40];};
struct SavedConfig {
  uint32_t magic;
  uint16_t schema;
  uint16_t count;
  uint32_t revision;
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
  uintptr_t legacy=reinterpret_cast<uintptr_t>(&_EEPROM_start)-XIP_BASE;
  return static_cast<uint32_t>(legacy-(bank==0?CONFIG_SECTOR_SIZE:0));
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
static void config_apply(const SavedConfig& c){
  for(unsigned i=0;i<CONFIG_SLOTS;i++){
    devices[i].id=c.entries[i].slave;
    devices[i].ws100=c.entries[i].type==0;
    memcpy(devices[i].name,c.entries[i].name,sizeof(devices[i].name));
    for(auto& reading:devices[i].readings)reading=Reading();
    devices[i].successes=devices[i].failures=0;
  }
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
  if(offset!=0x00FFF000u){Serial.println("CFG_FLASH_LAYOUT_UNEXPECTED");return;}
  SavedConfig a={},b={};
  bool va=config_bank_valid(0,&a),vb=config_bank_valid(1,&b);
  if(va||vb){
    config_active_bank=!va?1:!vb?0:int32_t(b.revision-a.revision)>0?1:0;
    config_apply(config_active_bank==0?a:b);
    Serial.print("CFG A/B LOADED bank=");Serial.print(config_active_bank);
    Serial.print(" rev=");Serial.println(config_revision);
    return;
  }
  // Existing on-device four/32-slot EEPROM-format sector remains readable
  // without EEPROM.begin() because the sector is memory mapped in XIP.
  SavedConfig c={};memcpy(&c,config_sector(1),sizeof(c));
  if(config_valid(c)){
    config_apply(c);config_active_bank=-1;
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
      if(!dev.ws100)c.print(",\"verification\":\"provisional\"");
      c.print(",\"status\":\"");c.print(json_status(v,i,dev.ws100));
      c.print("\",\"age_ms\":");
      if(v.valid)c.print(uint32_t(millis()-v.last_ok_ms));else c.print("null");
      c.print("}");
    }
    c.print("}}");c.flush();
  }
  c.println("]}");
}
static const char webpage[] PROGMEM=R"html(<!doctype html>
<html lang="de">
<head><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Energy Meter HA-FU · Messwerte</title>
<style>
:root{color-scheme:dark;--bg:#0e1721;--panel:#1b2b39;--edge:#375163;--text:#eaf1f5;--muted:#a9bdc9;--accent:#69dbba;--amber:#f6cb80}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--text);font:15px/1.5 system-ui,-apple-system,Segoe UI,sans-serif}
header,main,footer{max-width:1120px;margin:auto;padding:20px}header{padding-top:36px}
h1{font-size:clamp(23px,3vw,34px);margin:0 0 3px}h2{font-size:19px;margin:0 0 13px}h3{font-size:16px;margin:0 0 8px}
p{margin:7px 0;color:var(--muted)}small{font-size:12px;color:var(--muted)}
.card{background:var(--panel);border:1px solid var(--edge);border-radius:13px;padding:20px;margin:0 0 18px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:18px}
table{width:100%;border-collapse:collapse;line-height:1.55}td,th{padding:9px 5px;text-align:left;border-bottom:1px solid #354c5b}th{font-weight:600;color:var(--muted)}
td.num{text-align:right;font-variant-numeric:tabular-nums}th.num{text-align:right}
.state{font-weight:600;color:var(--accent)}.warn{color:var(--amber)}
.sub{color:var(--muted);font-size:13px}.eyebrow{letter-spacing:.1em;text-transform:uppercase;font-size:12px;color:var(--accent)}
input,select,button{font:inherit;border:1px solid #657e8d;border-radius:8px;padding:8px;background:#101d29;color:#fff;max-width:100%}
button{background:#206f64;border-color:#29917e;font-weight:650;cursor:pointer}
button:disabled{opacity:.55;cursor:default}input:focus,select:focus,button:focus{outline:2px solid #7cdcca;outline-offset:2px}
.configtable{overflow-x:auto}.configtable table{min-width:720px}
input.name{width:230px}input.slave{width:80px}input.pin{letter-spacing:.07em;width:250px}
.info{padding:12px;border:1px solid var(--edge);border-radius:8px;margin:12px 0}
#message{min-height:1.5em;color:var(--amber)}
</style></head>
<body>
<header><div class="eyebrow">RP2040 · RS485 / Modbus RTU</div>
<h1>Energy Meter HA-FU</h1>
<p>Konfigurierbare Energiezähler · automatischer Abruf alle 10 Sekunden · Live-Daten aus dem Gerätespeicher</p>
<p class="info" id="status">Verbindung wird aufgebaut …</p></header>
<main><h2>Aktuelle Messwerte</h2><div id="meters" class="grid"></div>
<section class="card" id="configuration"><h2>Geräteverwaltung</h2>
<p>Zähler jederzeit lokal hinzufügen, bearbeiten oder entfernen. Die Busadresse des physischen Zählers wird dabei nicht geändert. Die Änderungen werden direkt im RP2040-Flash gespeichert.</p>
<div class="configtable"><table><thead><tr><th>Slot</th><th>Anzeigename</th><th>Modbus-ID</th><th>Gerätetyp</th><th>Aktionen</th></tr></thead><tbody id="cfg-rows"></tbody></table></div>
<p class="sub" id="cfg-info">Konfiguration wird geladen …</p>
<h3>Weiteren Zähler hinzufügen</h3>
<div class="info" id="add-device">
<label>Name <input id="new-name" class="name" maxlength="39" placeholder="z. B. Küche"></label>
<label>Slave-ID <input id="new-slave" class="slave" type="number" min="1" max="247" value="5"></label>
<label>Typ <select id="new-type"><option value="ws">B+G WS100-1943</option><option value="dac">DAC1100 V2 (Registerprüfung offen)</option></select></label>
<button id="add-btn">Zähler hinzufügen</button>
</div>
<p class="warn">Nur für ein vertrauenswürdiges lokales Netzwerk: Konfigurationsänderungen sind bewusst ohne Anmeldung möglich. Keine Portfreigabe zum Internet verwenden.</p>
<p id="message" aria-live="polite"></p>
<small>Bis zu 32 Zähler. Bei vielen Teilnehmern werden die effektiven Aktualisierungsintervalle durch die begrenzte Modbus-Geschwindigkeit länger. Konfiguration in zwei getrennten Flash-Banken mit CRC und Commitmarker gespeichert; ein realer Power-Cut-Test steht noch aus.</small>
</section></main>
<footer><small>Aktualisierung alle 10 Sekunden. Veraltete Werte werden kenntlich gemacht; Busfehler erzeugen keine künstlichen Nullwerte.</small></footer>
<script>
const labels={
 voltage_v:['Spannung','V'],current_a:['Strom','A'],active_power_w:['Wirkleistung','W'],
 apparent_power_va:['Scheinleistung','VA'],reactive_power_var:['Blindleistung','var'],
 frequency_hz:['Netzfrequenz','Hz'],power_factor:['Leistungsfaktor',''],
 energy_import_kwh:['Energiebezug','kWh'],energy_export_kwh:['Energieeinspeisung','kWh'],
 voltage_candidate_v:['Spannung (vorläufig)','V'],
 current_candidate_a:['Strom (ungeprüft)','A'],
 active_power_candidate_w:['Wirkleistung (ungeprüft)','W'],
 reactive_power_candidate_var:['Blindleistung (ungeprüft)','var'],
 apparent_power_candidate_va:['Scheinleistung (ungeprüft)','VA'],
 power_factor_candidate:['Leistungsfaktor (ungeprüft)',''],
 frequency_candidate_hz:['Netzfrequenz (vorläufig)','Hz'],
 energy_import_candidate_kwh:['Energiebezug (ungeprüft)','kWh'],
 energy_export_candidate_kwh:['Energieeinspeisung (ungeprüft)','kWh']
};
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
let settingsRevision=-1,settingsInitialized=false;
async function getJSON(path){const r=await fetch(path,{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);return r.json();}
function renderMeters(dev,dat){
 const names=new Map(dev.devices.map(d=>[d.slave_id,d.name]));
 document.getElementById('meters').innerHTML=dat.devices.map(d=>{
  const name=names.get(d.slave_id)||('Zähler '+d.slave_id);
  const fields=Object.entries(d.fields).map(([k,v])=>{
   const labelUnit=labels[k]||[k,''],label=labelUnit[0],unit=labelUnit[1];
   const state=v.status==='ok'?'Aktuell':v.status==='stale'?'Veraltet':'Noch kein Wert';
   const val=v.value===null?'–':Number(v.value).toLocaleString('de-DE',{maximumFractionDigits:3})+(unit?' '+unit:'');
   const age=v.age_ms===null?'':' · '+Math.round(v.age_ms/1000)+' s alt';
   return '<tr><td>'+esc(label)+'</td><td class="num">'+esc(val)+'</td><td class="'+(v.status==='ok'?'state':'warn')+'">'+state+age+'</td></tr>';
  }).join('');
  return '<section class="card"><h2>'+esc(name)+'</h2><p class="sub">Modbus-Adresse '+d.slave_id+
    (Object.keys(d.fields).some(x=>x.includes('candidate'))?' · Registerzuordnung in Prüfung':'')+
    '</p><table><thead><tr><th>Messgröße</th><th class="num">Messwert</th><th>Status</th></tr></thead><tbody>'+fields+'</tbody></table></section>';
 }).join('');
}
function renderSettings(cfg){
 settingsRevision=cfg.revision;settingsInitialized=true;
 document.getElementById('cfg-info').textContent='Gespeichert: Revision '+cfg.revision+' · '+cfg.devices.length+' von '+cfg.max_devices+' Zählern';
 document.getElementById('cfg-rows').innerHTML=cfg.devices.map(d=>'<tr data-slot="'+d.slot+'">'+
  '<td>'+d.slot+'</td><td><input class="name" maxlength="39" value="'+esc(d.name)+'" aria-label="Name"></td>'+
  '<td><input class="slave" type="number" min="1" max="247" value="'+d.slave_id+'" aria-label="Modbus-Adresse"></td>'+
  '<td><select class="type"><option value="ws" '+(d.driver_type==='ws100_1943'?'selected':'')+'>B+G WS100-1943</option>'+
  '<option value="dac" '+(d.driver_type!=='ws100_1943'?'selected':'')+'>DAC1100 V2</option></select></td>'+
  '<td><button class="save" data-slot="'+d.slot+'">Speichern</button> <button class="delete" data-slot="'+d.slot+'">Löschen</button></td></tr>').join('');
}
async function postConfig(lines){
 const r=await fetch('/api/v1/config',{method:'POST',
  headers:{'Content-Type':'text/plain; charset=UTF-8','X-Local-Config':'1'},
  body:lines.join('\n'),cache:'no-store'});
 const data=await r.json();if(!r.ok||!data.ok)throw Error(data.error||('HTTP '+r.status));
 return data;
}
function validate(id,name){
 if(!name||new TextEncoder().encode(name).length>=40)throw Error('Name: 1–39 UTF-8-Bytes erlaubt.');
 if(!Number.isInteger(Number(id))||Number(id)<1||Number(id)>247)throw Error('Slave-ID muss zwischen 1 und 247 liegen.');
}

async function tick(){
 try{
  const [dev,dat,cfg]=await Promise.all([getJSON('/api/v1/devices'),getJSON('/api/v1/measurements'),getJSON('/api/v1/config')]);
  document.getElementById('status').textContent='Verbunden · Gerätelaufzeit '+Math.round(dat.uptime_ms/1000)+' s · Modbus '+(dat.polling?'aktiv':'pausiert');
  renderMeters(dev,dat);
  if(!settingsInitialized||(!document.querySelector('#cfg-rows :focus')&&settingsRevision!==cfg.revision))renderSettings(cfg);
 }catch(e){document.getElementById('status').textContent='Verbindung gestört: '+e.message;}
}
document.getElementById('cfg-rows').addEventListener('click',async e=>{
 const btn=e.target.closest('button');if(!btn)return;
 const row=btn.closest('tr'),slot=btn.dataset.slot,msg=document.getElementById('message');
 const id=row.querySelector('input.slave').value,name=row.querySelector('input.name').value.trim(),type=row.querySelector('select.type').value;
 let lines;
 try{
  if(btn.classList.contains('delete')){
   if(!confirm('Zähler '+name+' (Slave '+id+') wirklich entfernen?'))return;
   lines=['delete',slot];
  }else if(btn.classList.contains('save')){validate(id,name);lines=['update',slot,id,type,name];}
  else return;
  btn.disabled=true;msg.textContent='Speichere …';
  const data=await postConfig(lines);
  msg.textContent='Im RP2040 gespeichert · Revision '+data.revision;
  renderSettings(await getJSON('/api/v1/config'));await tick();
 }catch(err){msg.textContent='Aktion fehlgeschlagen: '+err.message;}
 finally{btn.disabled=false;}
});
document.getElementById('add-btn').addEventListener('click',async()=>{
 const btn=document.getElementById('add-btn'),msg=document.getElementById('message');
 const id=document.getElementById('new-slave').value,name=document.getElementById('new-name').value.trim();
 const type=document.getElementById('new-type').value;
 try{
  validate(id,name);btn.disabled=true;msg.textContent='Füge Zähler hinzu …';
  const data=await postConfig(['add',id,type,name]);
  msg.textContent='Zähler hinzugefügt · Revision '+data.revision;
  document.getElementById('new-name').value='';
  renderSettings(await getJSON('/api/v1/config'));await tick();
 }catch(err){msg.textContent='Hinzufügen fehlgeschlagen: '+err.message;}
 finally{btn.disabled=false;}
});

tick();setInterval(tick,10000);
</script></body></html>)html";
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
  bool get=strncmp(req,"GET ",4)==0;
  bool post=strncmp(req,"POST /api/v1/config ",20)==0;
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
    const char* problem=web_update_config(body);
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
    c.print("{\"schema_version\":2,\"revision\":");c.print(config_revision);
    c.print(",\"read_only\":false,\"requires_usb_unlock\":false,\"max_devices\":");c.print(CONFIG_SLOTS);
    c.print(",\"active_count\":");c.print(active_device_count());c.print(",\"devices\":");
    json_devices_array(c);
    c.println("}");
  }
  else if(strncmp(route,"/api/v1/devices ",16)==0){http_headers(c,"application/json; charset=utf-8");json_devices(c);}
  else if(strncmp(route,"/api/v1/info ",13)==0){
    http_headers(c,"application/json; charset=utf-8");
    c.print("{\"api_version\":1,\"firmware\":\"EM-HA-FU-1.0.1\",\"uptime_ms\":");c.print(millis());
    c.print(",\"polling\":");c.print(polling_enabled?"true":"false");
    c.print(",\"ip\":\"");c.print(Ethernet.localIP());c.println("\"}");
  }
  else if(strncmp(route,"/ ",2)==0 || strncmp(route,"/index.html ",12)==0){
    // W5500 default TCP TX buffer is 2048 bytes. A single print(webpage)
    // truncates the HTML/JS: stream in bounded chunks and drain before FIN.
    const size_t total=strlen(webpage);
    c.println("HTTP/1.1 200 OK");
    c.println("Content-Type: text/html; charset=utf-8");
    c.print("Content-Length: ");c.println(total);
    c.println("Connection: close");
    c.println("Cache-Control: no-store");
    c.println("X-Content-Type-Options: nosniff");
    c.println();
    for(size_t offset=0;offset<total;offset+=512){
      size_t n=total-offset;
      if(n>512)n=512;
      size_t written=c.write((const uint8_t*)webpage+offset,n);
      if(written!=n){Serial.println("HTTP_ERR SHORT_WRITE");break;}
      c.flush(); // ensure W5500 TX FIFO fully drained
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
        dev.successes++;poll_ok++;
        dev.consecutive_failures=0;dev.offline_until_ms=0;
      }
    }
    if(!ok){
      for(unsigned f=first;f<last;f++){
        Reading& reading=dev.readings[f];
        reading.error_count++;reading.next_due_ms=now+POLL_INTERVAL_MS;
      }
      dev.failures++;poll_fail++;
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
  current_role=r;if(r!=Role::MASTER)polling_enabled=false;led_last_toggle=millis();led_on=false;digitalWrite(LED_N,HIGH);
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
  pico_get_unique_board_id(&uid);mac[0]=0x02;for(int i=1;i<6;i++)mac[i]=uid.id[i+2];
  ram_ok=ramtest();flash_id();
  SPI.setRX(MISO_PIN);SPI.setTX(MOSI_PIN);SPI.setSCK(SCLK_PIN);SPI.begin();
  delay(20);digitalWrite(RST_N,HIGH);delay(180);spi_ok=wtest();
  uart_init(uart1,RTU_BAUD);gpio_set_function(TX_PIN,GPIO_FUNC_UART);gpio_set_function(RX_PIN,GPIO_FUNC_UART);
  uart_set_format(uart1,8,1,UART_PARITY_NONE);uart_set_hw_flow(uart1,false,false);
  uart_ok=uarttest();
  const uint8_t check[]={1,3,0,0,0,10};crc_ok=crc16(check,6)==0xcdc5;
  // Blink regardless of diagnosis result, so optical LED can be checked separately.
  led_on=false;digitalWrite(LED_N,HIGH);led_last_toggle=millis();
  boot_poll_at=millis()+2000;
  config_load();
  Serial.println(marker);status();
}
void loop(){
  led_tick();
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
         (!net_attempted || uint32_t(millis()-last_net_attempt)>=60000))network();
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
  if(net_ok){Ethernet.maintain();http_service();}
  if(millis()-last_status>=2000){last_status=millis();status();}
  delay(1);
}
