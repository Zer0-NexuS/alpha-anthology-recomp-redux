/* Read only the real container and Saturn IP header. No CPU execution. */
#include "chd_disc.h"
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=2||!alpha_saturn_chd_probe(argv[1]))return 2;
 disc d;saturn_ip ip;if(disc_open(&d,argv[1]))return 3;
 if(ip_read(&d,&ip)){disc_close(&d);return 4;}
 disc_close(&d);if(!alpha_saturn_supported_ip(&ip))return 5;
 saturn_ip wrong=ip;snprintf(wrong.product_no,sizeof(wrong.product_no),"T-0000G");
 if(alpha_saturn_supported_ip(&wrong))return 6;
 wrong=ip;snprintf(wrong.version,sizeof(wrong.version),"V0.000");if(alpha_saturn_supported_ip(&wrong))return 7;
 wrong=ip;wrong.valid=0;if(alpha_saturn_supported_ip(&wrong)||alpha_saturn_supported_ip(NULL))return 8;
 printf("{\"passed\":true,\"product\":\"%s\",\"version\":\"%s\",\"filename_used_for_identity\":false,\"wrong_product_version_and_invalid_header_rejected\":true}\n",ip.product_no,ip.version);return 0;
}
