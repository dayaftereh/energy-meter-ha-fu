#!/usr/bin/env python3
"""Read-only DNS-SD mDNS service query for LAN probe, no device writes."""
import argparse,socket,struct,time
GROUP="224.0.0.251"
SERVICE="_energy-meter._tcp.local"

def namewire(name):
    return b"".join(bytes((len(label),))+label.encode("ascii") for label in name.split("."))+b"\0"

def readname(pkt,pos,seen=None):
    seen=set() if seen is None else seen
    parts=[]
    jumps=0
    while True:
        if pos>=len(pkt):raise ValueError("name overflow")
        n=pkt[pos];pos+=1
        if n==0:break
        if n&0xc0==0xc0:
            if pos>=len(pkt):raise ValueError("compression overflow")
            p=((n&0x3f)<<8)|pkt[pos];pos+=1
            if p in seen or jumps>16:raise ValueError("loop")
            seen.add(p);part,_=readname(pkt,p,seen);parts.append(part);break
        if n&0xc0 or n>63 or pos+n>len(pkt):raise ValueError("bad label")
        parts.append(pkt[pos:pos+n].decode("utf-8","replace"))
        pos+=n
    return ".".join(parts),pos

def parse(data):
    if len(data)<12:raise ValueError("short dns")
    txid,flags,qd,an,ns,ar=struct.unpack_from("!HHHHHH",data)
    if not flags&0x8000:raise ValueError("not a response")
    pos=12
    for _ in range(qd):_,pos=readname(data,pos);pos+=4
    records=[]
    for _ in range(an+ns+ar):
        owner,pos=readname(data,pos)
        typ,klass,ttl,rdlen=struct.unpack_from("!HHIH",data,pos);pos+=10
        end=pos+rdlen
        if end>len(data):raise ValueError("truncated rdata")
        if typ==12:result,_=readname(data,pos)
        elif typ==33:
            _,_,port=struct.unpack_from("!HHH",data,pos)
            host,_=readname(data,pos+6);result=f"{host}:{port}"
        elif typ==1 and rdlen==4:result=socket.inet_ntoa(data[pos:end])
        elif typ==16:
            result=[];i=pos
            while i<end:
                k=data[i];i+=1
                result.append(data[i:i+k].decode("utf-8","replace"));i+=k
        else:result=data[pos:end].hex()
        records.append(dict(name=owner,type=typ,ttl=ttl,value=result,unique=bool(klass&0x8000)))
        pos=end
    return records

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--interface",default="192.168.5.27")
    cli.add_argument("--timeout",type=float,default=10)
    cli.add_argument("--expect-ip",default="192.168.5.200")
    args=cli.parse_args()
    sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM,socket.IPPROTO_UDP)
    sock.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    sock.setsockopt(socket.IPPROTO_IP,socket.IP_MULTICAST_IF,socket.inet_aton(args.interface))
    sock.setsockopt(socket.IPPROTO_IP,socket.IP_MULTICAST_TTL,1)
    sock.bind(("",5353))
    sock.setsockopt(socket.IPPROTO_IP,socket.IP_ADD_MEMBERSHIP,socket.inet_aton(GROUP)+socket.inet_aton(args.interface))
    packet=struct.pack("!HHHHHH",0,0,1,0,0,0)+namewire(SERVICE)+struct.pack("!HH",12,1)
    sock.settimeout(1)
    deadline=time.monotonic()+args.timeout;received=[]
    while time.monotonic()<deadline:
        sock.sendto(packet,(GROUP,5353))
        try:
            raw,(host,_)=sock.recvfrom(2048)
            if host!=args.expect_ip:continue
            entries=parse(raw)
            for item in entries:print("RECORD",item)
            received.extend(entries)
            if any(x["type"]==12 and x["name"]==SERVICE for x in received) and \
                    any(x["type"]==1 and x["value"]==args.expect_ip for x in received) and \
                    any(x["type"]==33 and x["value"].endswith(":80") for x in received) and \
                    any(x["type"]==16 for x in received):
                print("MDNS_DNS_SD_PASS",args.expect_ip)
                return 0
        except socket.timeout:continue
        except ValueError as ex:print("IGNORED_INVALID_PACKET",str(ex))
    print("MDNS_DNS_SD_NO_COMPLETE_RESPONSE",args.expect_ip,len(received))
    return 2
if __name__=="__main__":
    raise SystemExit(main())
