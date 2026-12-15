/* MAX-specific bounded AOT discovery from the verified relocated executable.
 * The linker-derived seed list is supplied; do not guess pointers from data. */
#include "container.h"
#include "analyze.h"
#include "emit.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc,char **argv) {
    if(argc!=4){fprintf(stderr,"usage: emit_max fixed.elf linker-seeds.txt outdir\n");return 2;}
    psp_blob blob;elf_info elf;psp_module_info module;
    if(psp_blob_read(argv[1],&blob)||elf_parse(blob.data,blob.size,&elf))return 3;
    if(elf.type!=2||elf.entry!=0x08804000u||elf.nsegments!=2||!elf.text_from_section)return 4;
    if(psp_modinfo_parse(blob.data,blob.size,elf.modinfo_offset,&module))return 5;
    const uint32_t bias=elf.seg[0].offset-elf.seg[0].addr;
    int nimports=psp_collect_imports(blob.data,blob.size,&module,bias,NULL,0);
    if(nimports!=181){fprintf(stderr,"unexpected imports: %d\n",nimports);return 6;}
    psp_import_entry *imports=calloc(nimports,sizeof *imports);
    if(psp_collect_imports(blob.data,blob.size,&module,bias,imports,nimports)!=nimports)return 7;
    a_analysis an={0};
    an.code=blob.data+elf.seg[0].offset;an.base=elf.seg[0].addr;
    an.size=elf.stub_addr+elf.stub_size-an.base;
    an.text_size=an.size;an.scan_base=elf.text_addr;an.scan_size=elf.text_size;an.scan_calls=1;
    an.stub_addr=elf.stub_addr;an.stub_size=elf.stub_size;
    an.image=an.code;an.image_base=an.base;an.image_size=elf.seg[0].filesz;
    FILE *file=fopen(argv[2],"r");if(!file)return 8;
    uint32_t *seeds=calloc(32768,sizeof *seeds);int count=0;unsigned address;
    while(fscanf(file,"%x",&address)==1){
        if(count==32768||address<an.base||address>=an.base+an.size||(address&3))return 9;
        seeds[count++]=address;
    }
    fclose(file);
    if(count!=10201){fprintf(stderr,"unexpected linker seed count: %d\n",count);return 10;}
    if(a_discover(&an,seeds,count))return 11;
    printf("MAX bounded AOT: seeds=%d functions=%d instructions=%llu invalid=%llu VFPU=%llu reached=%u executable=%u imports=%d\n",
           count,an.nfuncs,(unsigned long long)an.insns,(unsigned long long)an.invalid,
           (unsigned long long)an.vfpu,an.bytes_reached,an.size,an.nimports);
    emit_opts options={0};options.outdir=argv[3];options.prefix="max";options.module=module.name;
    options.imports=imports;options.nimports=nimports;
    int result=a_emit(&an,&options);
    a_analysis_free(&an);psp_blob_free(&blob);free(imports);free(seeds);
    return result?12:0;
}
