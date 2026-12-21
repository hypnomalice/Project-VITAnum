/* File-backed Platinum cartridge flash. Original SaveData code still owns its
 * alternating banks, checksums, confirmations and write ordering. Operations
 * complete synchronously, as in libntr's portable adapter, and publish their
 * result before invoking the original completion callback.
 */
#include <nitro.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define VITANUM_FLASH_SIZE (512u * 1024u)

extern void CARDi_VitanumBackupComplete(CARDResult, MIDmaCallback, void *);

static BOOL Range(u32 address,u32 size,const void *data)
{
    return address<=VITANUM_FLASH_SIZE && size<=VITANUM_FLASH_SIZE-address
        && (!size || data!=NULL);
}

static BOOL Complete(BOOL ok,BOOL writing,MIDmaCallback callback,void *arg)
{
    CARDi_VitanumBackupComplete(ok ? CARD_RESULT_SUCCESS
        : writing ? CARD_RESULT_TIMEOUT : CARD_RESULT_NO_RESPONSE,callback,arg);
    return ok;
}

static BOOL ReadBytes(u32 address,void *data,u32 size)
{
    if (!Range(address,size,data)) return FALSE;
    FILE *file=fopen("save.bin","rb");
    if (!file) {
        if (errno!=ENOENT) return FALSE;
        if (size) memset(data,0xff,size); // Unwritten cartridge flash is erased.
        return TRUE;
    }
    BOOL ok=fseek(file,address,SEEK_SET)==0;
    if (ok && size) {
        size_t got=fread(data,1,size,file);
        ok=!ferror(file) && (got==size || feof(file));
        if (ok && got<size) memset((unsigned char *)data+got,0xff,size-got);
    }
    if (fclose(file)!=0) ok=FALSE;
    return ok;
}

BOOL Vitanum_CardRead(u32 address,void *data,u32 size,MIDmaCallback callback,void *arg)
{
    return Complete(ReadBytes(address,data,size),FALSE,callback,arg);
}

static BOOL VerifyBytes(u32 address,const void *data,u32 size)
{
    if (!Range(address,size,data)) return FALSE;
    unsigned char buffer[1024];
    for (u32 offset=0;offset<size;) {
        u32 count=size-offset;
        if (count>sizeof(buffer)) count=sizeof(buffer);
        if (!ReadBytes(address+offset,buffer,count)
            || memcmp(buffer,(const unsigned char *)data+offset,count)!=0) return FALSE;
        offset+=count;
    }
    return TRUE;
}

BOOL Vitanum_CardVerify(u32 address,const void *data,u32 size,MIDmaCallback callback,void *arg)
{
    return Complete(VerifyBytes(address,data,size),TRUE,callback,arg);
}

static BOOL WriteBytes(u32 address,const void *data,u32 size,BOOL erased)
{
    if (!Range(address,size,erased ? (const void *)&erased : data)) return FALSE;
    if (!size) return TRUE;
    // Never truncate an existing save, including when open/create races.
    int descriptor=open("save.bin",O_RDWR|O_CREAT,0666);
    if (descriptor<0) return FALSE;
    FILE *file=fdopen(descriptor,"r+b");
    if (!file) { close(descriptor); return FALSE; }
    unsigned char buffer[1024];memset(buffer,0xff,sizeof(buffer));
    BOOL ok=fseek(file,0,SEEK_END)==0;
    long length=ok ? ftell(file) : -1;
    if (length<0) ok=FALSE;
    // Grow legacy short files with erased bytes while preserving every byte.
    while (ok && length<VITANUM_FLASH_SIZE) {
        u32 count=VITANUM_FLASH_SIZE-(u32)length;
        if (count>sizeof(buffer)) count=sizeof(buffer);
        ok=fwrite(buffer,1,count,file)==count;
        length+=count;
    }
    if (ok) ok=fseek(file,address,SEEK_SET)==0;
    for (u32 offset=0;ok && offset<size;) {
        u32 count=size-offset;
        if (count>sizeof(buffer)) count=sizeof(buffer);
        const void *bytes=erased ? buffer : (const unsigned char *)data+offset;
        ok=fwrite(bytes,1,count,file)==count;offset+=count;
    }
    if (ok && fflush(file)!=0) ok=FALSE;
    if (fclose(file)!=0) ok=FALSE;
    return ok;
}

BOOL Vitanum_CardWrite(u32 address,const void *data,u32 size,BOOL verify,
    MIDmaCallback callback,void *arg)
{
    BOOL ok=WriteBytes(address,data,size,FALSE);
    if (ok && verify) ok=VerifyBytes(address,data,size);
    return Complete(ok,TRUE,callback,arg);
}

BOOL Vitanum_CardErase(u32 address,u32 size,MIDmaCallback callback,void *arg)
{
    return Complete(WriteBytes(address,NULL,size,TRUE),TRUE,callback,arg);
}
