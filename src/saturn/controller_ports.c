#include "controller_ports.h"
#include <stdlib.h>
typedef struct input_port {
 const void *machine;uint16_t buttons;struct input_port *next;
} input_port;
static input_port *ports;
int alpha_saturn_pad2_attach(const void *machine){
 if(!machine)return 0;
 for(input_port *p=ports;p;p=p->next)if(p->machine==machine)return 1;
 input_port *p=calloc(1,sizeof(*p));if(!p)return 0;
 p->machine=machine;p->next=ports;ports=p;return 1;
}
void alpha_saturn_pad2_detach(const void *machine){
 for(input_port **p=&ports;*p;p=&(*p)->next){
  if((*p)->machine==machine){input_port *old=*p;*p=old->next;free(old);return;}
 }
}
int alpha_saturn_pad2_set(const void *machine,uint16_t buttons){
 if(buttons&0x0700u)return 0;
 for(input_port *p=ports;p;p=p->next)if(p->machine==machine){p->buttons=buttons;return 1;}
 return 0;
}
int alpha_saturn_pad2_get(const void *machine,uint8_t *lo,uint8_t *hi){
 if(!lo||!hi)return 0;
 for(input_port *p=ports;p;p=p->next)if(p->machine==machine){*lo=p->buttons;*hi=p->buttons>>8;return 1;}
 return 0;
}
