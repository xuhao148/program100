#include "basic_text_files.h"
#include "cw/program_api.h"
static void progress(int a,int b){(void)a;(void)b;}
static void release(void *p){if(p)CW_sys_free(p);}
static int exists(const uint16_t *path,int *present)
{
    struct {uint16_t index,type;uint32_t size,data_size,property,address;} info;
    uint16_t found[268];int h=-1,rc;
    *present=0;
    rc=CW_Bfile_FindFirst(path,&h,found,&info);
    /* OS2.00 fls0 reports no match as -1 on this filesystem, rather than the
     * -14 used by some other Bfile providers. Inspect metadata, not openability. */
    if(rc)return rc==-1||rc==-14?0:rc;
    *present=info.type==0?2:1;
    rc=CW_Bfile_FindClose(h);return rc<0?rc:0;
}
static int remove_file(const uint16_t *path)
{return CW_Bfile_DeleteEntry(path);}
static int rename_file(const uint16_t *a,const uint16_t *b)
{return CW_Bfile_RenameEntry(a,b);}
static int temporary(const uint16_t *path,uint16_t *out,size_t directory,int backup)
{
    static const char digits[]="0123456789ABCDEF";uint32_t serial;size_t i,j;int present,rc;
    for(i=0;i<directory;i++)out[i]=path[i];
    for(serial=0;serial<=0xffffffu;serial++){
        out[directory]='P';out[directory+1]=backup?'B':'T';
        for(i=0;i<6;i++)out[directory+2+i]=(uint16_t)digits[(serial>>((5-i)*4))&15];
        out[directory+8]='.';out[directory+9]='T';out[directory+10]='M';out[directory+11]='P';out[directory+12]=0;
        for(j=0;out[j]&&out[j]==path[j];j++);
        if(!out[j]&&!path[j])continue;
        if((rc=exists(out,&present)))return rc;
        if(!present)return 0;
    }
    return BASIC_PROGRAM_NO_MEMORY;
}
int basic_text_export(const uint16_t *path,const uint8_t *name,int replace)
{
    BasicProgramInfo info;uint8_t *data=0;uint16_t *temp=0,*backup;size_t n,i,directory=0;
    int rc,present,bytes=0,renamed_old=0;
    if(!path||!name)return BASIC_BAD_INPUT;
    if((rc=basic_program_info(name,&info)))return rc;
    if((rc=exists(path,&present)))return rc;
    if(present==2)return BASIC_PROGRAM_WRONG_TYPE;
    if(present&&!replace)return BASIC_PROGRAM_EXISTS;
    for(i=0;path[i];i++)if(path[i]=='\\')directory=i+1;
    if(!directory||directory>0x1fffffffu)return BASIC_BAD_INPUT;
    temp=CW_sys_malloc((directory+13)*4);
    data=CW_sys_malloc(info.payload_bytes);
    if(!temp||!data){rc=BASIC_PROGRAM_NO_MEMORY;goto done;}
    backup=temp+directory+13;
    if((rc=temporary(path,temp,directory,0)))goto done;
    if((rc=temporary(path,backup,directory,1)))goto done;
    if((rc=basic_program_read(name,0,data,info.payload_bytes,&n)))goto done;
    /* The fourth argument receives the converted byte count; the sixth selects
 * RUN or BASE mode. Convert into a staging file before replacing an existing file. */
    rc=CW_Basic_SaveText
        (temp,data,(int)n,&bytes,progress,info.header[8]==1);
    if(rc){remove_file(temp);goto done;}
    if(present){if((rc=rename_file(path,backup)))goto remove;renamed_old=1;}
    rc=rename_file(temp,path);
    if(rc){if(renamed_old&&rename_file(backup,path))rc=-41;goto remove;}
    if(renamed_old){rc=remove_file(backup);if(rc<0)goto done;}
    rc=0;goto done;
remove:
    remove_file(temp);
done:
    release(data);release(temp);return rc;
}
int basic_text_import(const uint16_t *path,const uint8_t *name,int replace)
{
    BasicProgramInfo info;uint8_t header[10]={0},*data=0,*grown;
    int h,rc,size,count=0,mode=0;size_t capacity;unsigned i;
    if(!path||!name)return BASIC_BAD_INPUT;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    rc=basic_program_info(name,&info);
    if(rc==0){if(!replace)return BASIC_PROGRAM_EXISTS;for(i=0;i<10;i++)header[i]=info.header[i];}
    else if(rc!=BASIC_PROGRAM_NOT_FOUND)return rc;
    h=CW_Bfile_OpenFile_OS(path,0,0);
    if(h<0)return h;
    size=CW_Bfile_GetFileSize_OS(h);rc=CW_Bfile_CloseFile_OS(h);
    if(size<0)return size;
    if(rc<0)return rc;
    capacity=(size_t)size+1;if(capacity<256)capacity=256;
    for(;;){
        if(capacity>0x7fffffffu){rc=BASIC_PROGRAM_NO_MEMORY;break;}
        grown=CW_sys_realloc(data,(int)capacity);
        if(!grown){rc=BASIC_PROGRAM_NO_MEMORY;break;}data=grown;count=0;mode=0;
        rc=CW_Basic_LoadText
            (path,data,(int)capacity-1,&count,progress,&mode);
        if(rc==5){capacity*=2;continue;}
        if(rc)break;
        if(count<0||(size_t)count>=capacity){rc=BASIC_PROGRAM_BAD_RECORD;break;}
        data[count]=0;header[8]=(uint8_t)mode;
        rc=basic_program_write(name,header,data,(size_t)count+1,replace);break;
    }
    release(data);return rc;
}
