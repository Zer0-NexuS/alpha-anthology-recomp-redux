/* 32-Mbit expansion map and SH-2 bus aliases. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
static saturn s;
static unsigned checks;
static void check(int ok,const char *what){++checks;if(!ok){fprintf(stderr,"FAIL %s\n",what);exit(1);}}
int main(void){
 saturn_init(&s);
 check(bus_r32(&s,0x02400000)==0,"lower RAM initially clear");
 check(bus_r32(&s,0x027ffffc)==0,"upper RAM initially clear");
 bus_w32(&s,0x02400000,0x12345678);
 check(bus_r8(&s,0x02400000)==0x12,"big endian byte 0");
 check(bus_r16(&s,0x02400002)==0x5678,"big endian word");
 check(bus_r32(&s,0x22400000)==0x12345678,"cache-through alias");
 bus_w16(&s,0x227ffffe,0xa5c3);
 check(bus_r32(&s,0x027ffffc)==0x0000a5c3,"upper bound and alias");
 check(bus_r32(&s,0x02400000)==0x12345678,"4 MiB span has no 1 MiB mirroring");
 bus_w8(&s,0x02500000,0x9a);
 check(bus_r8(&s,0x02500000)==0x9a,"second MiB writable");
 check(bus_r8(&s,0x02400000)==0x12,"second MiB independent");
 check(bus_r8(&s,0x04fffffe)==0xff,"ID high byte");
 check(bus_r8(&s,0x04ffffff)==0x5c,"ID low byte");
 check(bus_r16(&s,0x04fffffe)==0xff5c,"ID word");
 check(bus_r32(&s,0x04fffffc)==0xffffff5c,"ID bus long");
 check(bus_r32(&s,0x02800000)==0xffffffff,"outside cartridge floats high");
 check(bus_r32(&s,0x023ffffc)==0xffffffff,"below cartridge floats high");
 printf("{\"checks\":%u,\"passed\":true}\n",checks);
 return 0;
}
