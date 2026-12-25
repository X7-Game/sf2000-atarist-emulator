/*
* Castaway
*  (C) 1994 - 2002 Martin Doering, Joachim Hoenig
*
* fdc.c - wd1772/dma emulation
*
* This file is distributed under the GPL, version 2 or at your
* option any later version.  See doc/license.txt for details.
*
* revision history
*  23.05.2002  0.02.00 JH  FAST1.0.1 code import: KR -> ANSI, restructuring
*  09.06.2002  0.02.00 JH  Renamed io.c to st.c again (io.h conflicts with system headers)
*/
static char     sccsid[] = "$Id: fdc.c,v 1.2 2002/06/08 23:31:58 jhoenig Exp $";
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "config.h"
#ifndef NO_ZLIB
#include "unzip.h"
#endif
#include "st.h"
#include "savedisk.h"
#include "x7disks.h"
#include "m68k_intrf.h"

#define DISKNULL \
	"\0\0\0\0\0\0\0\0\0\0" \
	"\0\0\0\0\0\0\0\0\0\0" \
	"\0\0\0\0\0\0\0\0\0\0" \
	"\0\0\0\0\0\0\0\0\0\0" \
	"\0\0\0\0\0\0\0\0\0\0" \
	"\0\0\0\0\0\0\0\0\0\0" \
	"\0\0\0\0\0\0\0\0\0\0" \
	"\0\0\0\0\0\0\0\0\0"

int fdc_commands_executed=0;

extern int dcastaway_disc_writed[2];
void dcastaway_disc_initsave(unsigned num);

/*
* FDC Registers
*/
extern int readdsk;
unsigned char   fdc_data, fdc_track, fdc_sector, fdc_status, fdc_command, fdc_motor;
unsigned char   fdc_int = 0;
char     fdcdir=1;
unsigned char	disk_ejected[2]={0,1};
unsigned char	disk_changed[2];
struct Disk     disk[2] = {
    { NULL, DISKNULL, 0, SIDES, TRACKS, SECTORS, SECSIZE },
    { NULL, DISKNULL, 0, SIDES, TRACKS, SECTORS, SECSIZE },
};

typedef struct {
	uint16 ID;					// Word	ID marker, should be $0E0F
	uint16 SectorsPerTrack;		// Word	Sectors per track
	uint16 Sides;				// Word	Sides (0 or 1; add 1 to this to get correct number of sides)
	uint16 StartingTrack;		// Word	Starting track (0-based)
	uint16 EndingTrack;			// Word	Ending track (0-based)
} MSAHEADERSTRUCT;
#define STMemory_Swap68000Int(val) ((val<<8)|(val>>8))


unsigned char msabuff[MAX_DISC_SIZE];

unsigned char disc[2][MAX_DISC_SIZE];
int discpos[2];

int discread(unsigned char *buf,int a,int len,int discn)
{
	int i;
	uint8 val1,val2,*dbuf;
	dbuf=buf;
	for (i=0;i<len;i++) *buf++=disc[discn][discpos[discn]+i];
#ifdef BYTES_SWAP
	for (i=0; i<len; i+=2) {
		val1 = dbuf[i];
		val2 = dbuf[i+1];
		dbuf[i] = val2;
		dbuf[i+1] =val1;
	}
#endif
	discpos[discn]=discpos[discn]+i;
	readdsk |= ( discn + 1 );
	return len;
}

int discwrite(unsigned char *buf,int a,int len,int discn)
{
	int i;
	uint8 val1,val2,*dbuf;
	dbuf=buf;
	dcastaway_disc_writed[discn]=1;
	for (i=0;i<len;i++) disc[discn][discpos[discn]+i]=*buf++;
#ifdef BYTES_SWAP
	for (i=0; i<len; i+=2) {
		val1 = disc[discn][discpos[discn]+i];
		val2 = disc[discn][discpos[discn]+i+1];
		disc[discn][discpos[discn]+i] = val2;
		disc[discn][discpos[discn]+i+1] =val1;
	}
#endif
	discpos[discn]=discpos[discn]+i;
	return len;
}

int discseek(int discn,int pos,int a)
{
	if (pos>(1050*1024)){
		return -1;
	}
	discpos[discn]=pos;
	return 0;
}

#ifndef NO_ZLIB
int unzipdisk(unsigned char *RomPath,unsigned char *buf)
{
    unzFile fp;
    unsigned long gROMLength; //size in bytes of the ROM


	if(fp = unzOpen((const char *)RomPath))
	{
		unsigned char szFileName[256];
		if(unzGoToFirstFile(fp) == UNZ_OK)
		{
			do
			{
				unz_file_info file_info;
				if(unzGetCurrentFileInfo(fp,&file_info, (char *)szFileName,256,NULL,0,NULL,0) == UNZ_OK)
				{
					if(strcasecmp((const char *)&szFileName[strlen((const char *)szFileName) - 3],".st") == 0||strcasecmp((const char *)&szFileName[strlen((const char *)szFileName) - 4],".msa") == 0)
					{
						gROMLength = file_info.uncompressed_size;
						if(unzOpenCurrentFile(fp)== UNZ_OK)
						{
							if(unzReadCurrentFile(fp,buf ,gROMLength) == (int)( gROMLength))
							{
								unzClose(fp);
								return gROMLength;
							}
							else
							{
								unzClose(fp);
								return 0;
							}
							unzCloseCurrentFile(fp);
						}
						else
						{
							unzClose(fp);
							return 0;
						}
					}
				}
				else
				{
					unzClose(fp);
					return 0;
				}
			}
			while(unzGoToNextFile(fp) == UNZ_OK);
		}
		unzClose(fp);
	}
	return 0;
}
#else
/* NO_ZLIB - stub unzipdisk that returns 0 (no zip support) */
int unzipdisk(unsigned char *RomPath,unsigned char *buf)
{
	return 0;
}
#endif

int MSA_UnCompress(unsigned char *pBuffer)
{
	MSAHEADERSTRUCT *pMSAHeader;
	unsigned char *pMSAImageBuffer,*pImageBuffer;
	unsigned char Byte,Data;
	int ImageSize = 0;
	int i,Track,Side,DataLength,NumBytesUnCompressed,RunLength;
	for (i=0;i<1050*1024;i++) msabuff[i]=pBuffer[i];
	// Is an '.msa' file?? Check header
	pMSAHeader = (MSAHEADERSTRUCT *)msabuff;
	if (pMSAHeader->ID==0x0F0E) {
		// First swap 'header' words around to PC format - easier later on
		pMSAHeader->SectorsPerTrack = STMemory_Swap68000Int(pMSAHeader->SectorsPerTrack);
		pMSAHeader->Sides = STMemory_Swap68000Int(pMSAHeader->Sides);
		pMSAHeader->StartingTrack = STMemory_Swap68000Int(pMSAHeader->StartingTrack);
		pMSAHeader->EndingTrack = STMemory_Swap68000Int(pMSAHeader->EndingTrack);
		
		// Set pointers
		pImageBuffer = (unsigned char *)pBuffer;
		pMSAImageBuffer = (unsigned char *)((unsigned long)msabuff+sizeof(MSAHEADERSTRUCT));
		
		// Uncompress to memory as '.ST' disc image - NOTE assumes 512 bytes per sector(use NUMBYTESPERSECTOR define)!!!
		for(Track=pMSAHeader->StartingTrack; Track<(pMSAHeader->EndingTrack+1); Track++) {
			for(Side=0; Side<(pMSAHeader->Sides+1); Side++) {
				// Uncompress MSA Track, first check if is not compressed
				DataLength = ((uint16)(*pMSAImageBuffer)<<8)|((uint16)(*(pMSAImageBuffer+1))&0xff);
				pMSAImageBuffer += sizeof(short int);
				if (DataLength==(512*pMSAHeader->SectorsPerTrack)) {
					// No compression on track, simply copy and continue
					memcpy(pImageBuffer,pMSAImageBuffer,512*pMSAHeader->SectorsPerTrack);
					pImageBuffer += 512*pMSAHeader->SectorsPerTrack;
					pMSAImageBuffer += DataLength;
				}
				else {
					// Uncompress track
					NumBytesUnCompressed = 0;
					while(NumBytesUnCompressed<(512*pMSAHeader->SectorsPerTrack)) {
						Byte = *pMSAImageBuffer++;
						if (Byte!=0xE5) {												// Compressed header??
							*pImageBuffer++ = Byte;										// No, just copy byte
							NumBytesUnCompressed++;
						}
						else {
							Data = *pMSAImageBuffer++;									// Byte to copy
							RunLength =((uint16)(*pMSAImageBuffer)<<8)|((uint16)(*(pMSAImageBuffer+1))&0xff);	// For length
							// Limit length to size of track, incorrect images may overflow
							if ( (RunLength+NumBytesUnCompressed)>(512*pMSAHeader->SectorsPerTrack) )
								RunLength = (512*pMSAHeader->SectorsPerTrack)-NumBytesUnCompressed;
							pMSAImageBuffer += sizeof(short int);
							for(i=0; i<RunLength; i++)
								*pImageBuffer++ = Data;									// Copy byte
							NumBytesUnCompressed += RunLength;
						}
					}
				}					
			}
		}
		
		// Set size of loaded image
		ImageSize = (unsigned long)pImageBuffer-(unsigned long)pBuffer;
	}
	
	// Return number of bytes loaded, '0' if failed
	return(ImageSize);
}


char *dcastaway_image_file=(char *)&disk[0].name[0];
char *dcastaway_image_file2=(char *)&disk[1].name[0];

/* X7 Game: a drive with an .ipf in it. FDCCommand() reads the sectors as they
 * are on the disk, so a copy protection finds what it looks for; there is no
 * image in disc[]. */
static struct x7fdc *ipf[2];
static unsigned char dma_fifo[16];
static int dma_fill;
int dma_part;           /* bytes of the 512-byte block that is under way */
static unsigned char track[8192];
static struct {
    int step;           /* bytes of track[] in the time of a line; 0: no job */
    uint32_t pos, len;
    int drive, side;
    int status;         /* of the sector in track[] */
    int turns;          /* lines in which the next sector may still come by */
    int wait;           /* lines until the sector comes by */
} job;                  /* a read command at work */

void FDCdmareset(void)
{
    dma_fill = dma_part = 0;
}

/* The DMA chip writes 16 bytes at a time into memory, until its count of
 * 512-byte blocks is used up. After that it takes nothing more. */
static void ipf_dma(const unsigned char *p, uint32_t n)
{
    long address = (dma_adrh << 16) + (dma_adrm << 8) + dma_adrl;
    int i;

    while (n-- && dma_scr) {
        dma_fifo[dma_fill++] = *p++;
        if (dma_fill < 16)
            continue;
        dma_fill = 0;
        if (address + 16 <= MEMSIZE)
            for (i = 0; i < 16; i++)
#ifdef BYTES_SWAP
                membase[address + (i ^ 1)] = dma_fifo[i];
#else
                membase[address + i] = dma_fifo[i];
#endif
        address += 16;
        dma_part += 16;
        if (dma_part >= 512) {
            dma_part = 0;
            dma_scr--;
        }
    }
    dma_adrl = address & 0xff;
    dma_adrm = (address >> 8) & 0xff;
    dma_adrh = (address >> 16) & 0xff;
    dma_sr = dma_scr ? 3 : 1;
}

static void job_start(int drive, int side, int step)
{
    memset(&job, 0, sizeof(job));
    job.drive = drive;
    job.side = side;
    job.step = step;
    fdc_status |= 0x01;
    mfp_gpip |= 0x20;
}

static void job_done(void)
{
    job.step = 0;
    fdc_status &= ~0x01;
    mfp_iprb |= (0x80 & mfp_ierb);
    mfp_gpip &= ~0x20;
}

static void next_sector(void)
{
    job.pos = job.len = 0;
    job.status = !ipf[job.drive] ? X7FDC_NOT_FOUND :
        x7fdc_read_sector(ipf[job.drive], disk[job.drive].head, job.side,
                          fdc_track, fdc_sector, track, &job.len);
}

/* What a command reads comes in line by line. Programs watch how far the DMA
 * chip is and stop the command there: READ SECTOR multiple doesn't end by
 * itself before the disk has turned five times without the next sector, and
 * a copy protection has its own code right behind the part of READ TRACK that
 * it wants. So a track comes at the disk's own speed, two bytes in a line;
 * for sectors it is enough that they don't come all at once. The disk also
 * has to turn to the sector; that time is left out, so games load faster than
 * on the machine. But Anarchy has its stack among the CPU's exception vectors
 * and loads over them, and is done with that only a frame later. */
void FDCline(void)
{
    uint32_t n = job.len - job.pos;

    if (!job.step)
        return;
    if (job.wait) {
        job.wait--;
        return;
    }
    if (n) {
        if (n > (uint32_t)job.step)
            n = job.step;
        ipf_dma(track + job.pos, n);
        job.pos += n;
        return;
    }
    if (job.turns) {
        if (--job.turns)
            return;
    } else {
        fdc_status |= job.status;
        if ((fdc_command & 0xf0) == 0x90 &&
            !(job.status & (X7FDC_NOT_FOUND | X7FDC_BAD_CRC))) {
            fdc_sector++;
            next_sector();
            if (job.status & X7FDC_NOT_FOUND)
                job.turns = 5 * 10 * 313;
            return;
        }
    }
    if (job.status & X7FDC_NOT_FOUND)
        fdc_status |= X7FDC_NOT_FOUND;
    job_done();
}

/* Before a state is saved: it doesn't hold the data that are on the way */
void FDCfinish(void)
{
    while (job.step && !job.turns && dma_scr && fdc_command < 0xa0)
        FDCline();
}

/* After a state was loaded: a READ SECTOR multiple has brought what its program
 * wants and waits to be stopped; any other command ends here. */
void FDCstop(void)
{
    job.step = 0;
    if (!(fdc_status & 0x01))
        return;
    if ((fdc_command & 0xf0) == 0x90) {
        job_start(0, 0, 1);
        job.status = X7FDC_NOT_FOUND;
        job.turns = 5 * 10 * 313;
    } else {
        job_done();
    }
}

/* The read and write commands, with the chip's own answers */
static void ipf_command(int drv, int side)
{
    unsigned char id[6];
    int st;

    dma_sr = dma_scr ? 3 : 1;
    switch (fdc_command & 0xf0) {
    case 0x80:                  /* READ SECTOR */
    case 0x90:                  /* READ SECTOR multiple */
        job_start(drv, side, 32);
        if ((M68KCONTEXT.areg[7] & 0xffffff) < 0x100)
            job.wait = 313;
        next_sector();
        break;
    case 0xc0:                  /* READ ADDRESS */
        st = x7fdc_read_address(ipf[drv], disk[drv].head, side, id);
        fdc_status |= st;
        if (!(st & X7FDC_NOT_FOUND)) {
            ipf_dma(id, 6);
            fdc_sector = id[0];
        }
        break;
    case 0xe0:                  /* READ TRACK */
        job_start(drv, side, 2);
        job.len = x7fdc_read_track(ipf[drv], disk[drv].head, side, track,
                                   sizeof(track));
        break;
    default:                    /* the writes: the disk is protected */
        fdc_status |= 0x40;
        break;
    }
    readdsk |= drv + 1;
}

static int is_ipf_name(const char *name)
{
    size_t l = strlen(name);

    return l > 4 && !strcasecmp(name + l - 4, ".ipf");
}

int FDCInit(int i)
{
    unsigned char  *buf;
    memset((void *)&disc[i][0],0,MAX_DISC_SIZE);
    int             len,len2,calcsides,calcsectors,calctracks,badbootsector = 0;
	discpos[i]=0;

	x7fdc_close(ipf[i]);
	ipf[i] = NULL;
	if (is_ipf_name(disk[i].name)) {
		ipf[i] = x7fdc_open(disk[i].name);
		disk[i].file = NULL;
		disk[i].head = 0;
		disk[i].sides = 2;
		disk[i].tracks = 90;
		disk[i].sectors = 11;
		disk[i].secsize = 512;
		disk[i].disksize = 0;
		disk_ejected[i] = !ipf[i];
		disk_changed[i] = 1;
		fdc_status |= 0x40;
		fdc_track = 0;
		/* the changes of a disk before this one are not this one's */
		dcastaway_disc_initsave(i);
		return 0;
	}
	if (NULL != (disk[i].file = fopen (disk[i].name, "rb"))) {
		buf=&disc[i][0];
		fclose(disk[i].file);
		len=unzipdisk((unsigned char*)disk[i].name,buf);
		if (len<=0)
		{
			disk[i].file=fopen (disk[i].name, "rb");
			fseek(disk[i].file,0,SEEK_END);
			len=ftell(disk[i].file);
			if (len > MAX_DISC_SIZE)
				len = 0;	/* not a disk */
			fseek(disk[i].file,0,SEEK_SET);
			if (len > 0 && fread(buf,1,len,disk[i].file) != (size_t)len)
				len = 0;
			fclose(disk[i].file);
		}
		disk[i].file = NULL;
		disk[i].disksize = len;
		if (len <= 0) {
			disk_ejected[i] = 1;
			dcastaway_disc_initsave(i);
			return 0;
		}
		len2=MSA_UnCompress(buf);
		if (len2) len=len2;
		
        disk[i].head = 0;
        disk[i].sides = (int) *(buf + 26);
        disk[i].sectors = (int) *(buf + 24);
        disk[i].secsize = 512; //(int) ((*(buf + 12) << 8) | *(buf + 11));
		if (disk[i].sectors * disk[i].sides)
			disk[i].tracks = (int) ((*(buf + 20) << 8) | *(buf + 19)) /
            (disk[i].sectors * disk[i].sides);
        
		// Second Check more precise 
		if (len> (500*1024)) calcsides = 2;
		else calcsides = 1;
		if (!(((len/calcsides)/512)%9)&&(((len/calcsides)/512)/9)<86) calcsectors=9;
		else if (!(((len/calcsides)/512)%10)&&(((len/calcsides)/512)/10)<86) calcsectors=10;
		else if (!(((len/calcsides)/512)%11)&&(((len/calcsides)/512)/11)<86) calcsectors=11;
		else if (!(((len/calcsides)/512)%12)) calcsectors=12;
		calctracks =((len/calcsides)/512)/calcsectors;
		
		if (disk[i].sides!=calcsides||disk[i].sectors!=calcsectors||disk[i].tracks!=calctracks){
			if (disk[i].sides==calcsides&&disk[i].sectors==calcsectors){
				disk[i].tracks=calctracks;
				badbootsector=0;
			}else{
				disk[i].sides=calcsides;
				disk[i].tracks=calctracks;
				disk[i].sectors=calcsectors;
				badbootsector=(i<<24)|(calcsides<<16)|(calctracks<<8)|(calcsectors);
			}
			
		}else{
			badbootsector=0;
		}
		disk_ejected[i]=0;
		disk_changed[i]=1;
		fdc_status |= 0x40;
		disk[i].head = 0;
		fdc_track = 0;
	}
	
	dcastaway_disc_initsave(i);

	return badbootsector;
}

void FDCchange(int i){
	disk[(i>>24)&0xff].sides=(i>>16)&0xff;
	disk[(i>>24)&0xff].tracks=(i>>8)&0xff;
	disk[(i>>24)&0xff].sectors=i&0xff;
}

void FDCeject(int num){
	int i;
	x7fdc_close(ipf[num]);
	ipf[num] = NULL;
	for (i=0;i<1050*1024;i++) disc[num][i]=0;
	disk[num].file = NULL;
	sprintf(disk[num].name,"disk%01d",num);
	disk[num].sides = SIDES;
	disk[num].tracks = TRACKS;
	disk[num].sectors = SECTORS;
	disk[num].secsize = 512;
	disk_ejected[num]=1;
	fdc_status |= 0x40;
}

void            FDCCommand(void)
{
    static char     motor = 1;
    int             sides, drives;
    long            address;    /* dma target/source address */
    long            offset;     /* offset in disk file */
    unsigned long   count;      /* number of byte to transfer */
    char           *buffer;
	int n;

    if (fdc_commands_executed<64)
    	fdc_commands_executed++;
    /* DMA target/source address */
    address = (dma_adrh << 16) + (dma_adrm << 8) + dma_adrl;
	/*	if (address>MEMSIZE){
	#ifdef DISASS
	StartDisass();
	exit(1);
	#endif
	fdc_status |= 0x10;
	   return;	
	   
		 
		   
			 }
	*/
	buffer = (char *)(membase + address);
    /* status of side select and drive select lines */
    sides = (~psg[14]) & 0x1;
    drives = (~psg[14]) & 0x6;
    if (disk_ejected[drives>>2]==1) drives=2;
	switch (drives) {
    case 2:                     /* Drive A */
        drives = 0;
        break;
    case 4:                     /* Drive B */
        drives = 1;
        break;
    case 6:                     /* both, error */
    case 0:                     /* no drive selected */
        drives = -1;
        break;
    }
    fdc_status = 0;             /* clear fdc status */
    job.step = 0;
    if (fdc_command < 0x80) {   /* TYPE-I fdc commands */
        if (drives >= 0) {      /* drive selected */
            switch (fdc_command & 0xf0) {
            case 0x00:          /* RESTORE */
                disk[drives].head = 0;
                fdc_track = 0;
                break;
            case 0x10:          /* SEEK */
                disk[drives].head += (fdc_data - fdc_track);
                fdc_track = fdc_data;
                if (disk[drives].head < 0
					|| disk[drives].head >= disk[drives].tracks)
                    disk[drives].head = 0;
                break;
            case 0x30:          /* STEP */
                fdc_track += fdcdir;
            case 0x20:
                disk[drives].head += fdcdir;
                break;
            case 0x50:          /* STEP-IN */
                fdc_track++;
            case 0x40:
                if (disk[drives].head < disk[drives].tracks)
                    disk[drives].head++;
                fdcdir = 1;
                break;
            case 0x70:          /* STEP-OUT */
                fdc_track--;
            case 0x60:
                if (disk[drives].head > 0)
                    disk[drives].head--;
                fdcdir = -1;
                break;
            }
            /* the drive's own stops */
            if (disk[drives].head < 0)
                disk[drives].head = 0;
            if (disk[drives].head > 89)
                disk[drives].head = 89;
            if (disk[drives].head == 0) {
                fdc_status |= 0x4;
            }
            if (disk[drives].head != fdc_track && fdc_command & 0x4) {  /* Verify? */
                fdc_status |= 0x10;
            }
            if (motor) {
                fdc_status |= 0x20;     /* spin-up flag */
            }
        } else {                /* no drive selected */
            fdc_status |= 0x10;
        }
    } else if ((fdc_command & 0xf0) == 0xd0) {  /* FORCE INTERRUPT */
        if (fdc_command == 0xd8) {
            fdc_int = 1;
        } else if (fdc_command == 0xd0) {
            fdc_int = 0;
        }
    } else {                    /* OTHERS */
        if (drives >= 0 && ipf[drives]) {
            ipf_command(drives, sides);
        } else if (drives >= 0) {      /* drive selected */
            /* offset within floppy-file */
            offset = disk[drives].secsize *
                (((disk[drives].sectors * disk[drives].sides * disk[drives].head))
				+ (disk[drives].sectors * sides) + (fdc_sector - 1));
            switch (fdc_command & 0xf0) {
            case 0x80:          /* READ SECTOR */
                count = 512;
                if (!discseek (drives, offset, 0)) {
					if (address<MEMSIZE){
						if (count == discread ((unsigned char*)buffer, 1, count, drives)) {
							address += count;
							dma_adrl = address & 0xff;
							dma_adrm = (address >> 8) & 0xff;
							dma_adrh = (address >> 16) & 0xff;
							dma_scr = 0;
							dma_sr = 1;
							break;
						}
					}else{
                        address += count;
                        dma_adrl = address & 0xff;
                        dma_adrm = (address >> 8) & 0xff;
                        dma_adrh = (address >> 16) & 0xff;
                        dma_scr = 0;
                        dma_sr = 1;
						mfp_gpip |= 0x20;
						fdc_status |= 0x1;
                        break;
					}
                }
                fdc_status |= 0x10;
                dma_sr = 1;
                break;
			case 0x90:			/* READ SECTOR multiple */
				count = dma_scr * 512;
				if (count+(fdc_sector-1)*512>disk[drives].sectors*512) count=disk[drives].sectors*512-(fdc_sector-1)*512;
                if (!discseek (drives, offset, 0)) {
					if (address<MEMSIZE){
						if (count == discread ((unsigned char *)buffer, 1, count, drives)) {
							address += count;
							dma_adrl = address & 0xff;
							dma_adrm = (address >> 8) & 0xff;
							dma_adrh = (address >> 16) & 0xff;
							dma_scr = 0;
							dma_sr = 1;
							fdc_sector += count/disk[drives].secsize;
							break;
						}
					}else{
                        address += count;
                        dma_adrl = address & 0xff;
                        dma_adrm = (address >> 8) & 0xff;
                        dma_adrh = (address >> 16) & 0xff;
                        dma_scr = 0;
                        dma_sr = 1;
						mfp_gpip |= 0x20;
						fdc_status |= 0x1;
                        break;
					}
				}
				fdc_status |= 0x10;
                dma_sr = 1;
                break;
            case 0xa0:          /* WRITE SECTOR */
                count = dma_scr * 512;
                if (address + count <= MEMSIZE && !discseek (drives, offset, 0)) {
                    if (count == discwrite ((unsigned char *)buffer, 1, count, drives)) {
                        address += count;
                        dma_adrl = address & 0xff;
                        dma_adrm = (address >> 8) & 0xff;
                        dma_adrh = (address >> 16) & 0xff;
                        dma_scr = 0;
                        dma_sr = 1;
                        break;
                    }
                }
                fdc_status |= 0x10;
                dma_sr = 1;
                break;
            case 0xb0:          /* WRITE SECTOR multiple */
                count = dma_scr * 512;
                if (address + count <= MEMSIZE && !discseek (drives, offset, 0)) {
                    if (count == discwrite ((unsigned char *)buffer, 1, count, drives)) {
                        address += count;
                        dma_adrl = address & 0xff;
                        dma_adrm = (address >> 8) & 0xff;
                        dma_adrh = (address >> 16) & 0xff;
                        dma_scr = 0;
                        dma_sr = 1;
                        fdc_sector += dma_scr * (512 / disk[drives].secsize);
                        break;
                    }
                }
                fdc_status |= 0x10;
                dma_sr = 1;
                break;
            case 0xc0:          /* READ ADDRESS */
                fdc_status |= 0x10;
                break;
            case 0xe0:          /* READ TRACK */
				count = disk[drives].sectors * 512;
				offset = disk[drives].secsize *
					(((disk[drives].sectors * disk[drives].sides * disk[drives].head))
					+ (disk[drives].sectors * sides));
                if (!discseek (drives, offset, 0)) {
					if (address<MEMSIZE){
						if (dma_scr==0x1f){
							count=0;
							address += 302;
						}
						if (count == discread ((unsigned char *)buffer, 1, count, drives)) {
							dma_adrl = address & 0xff;
							dma_adrm = (address >> 8) & 0xff;
							dma_adrh = (address >> 16) & 0xff;
							dma_scr = 0;
							dma_sr = 1;
							break;
						}
					}else{
                        address += 302;
                        dma_adrl = address & 0xff;
                        dma_adrm = (address >> 8) & 0xff;
                        dma_adrh = (address >> 16) & 0xff;
                        dma_scr = 0;
                        dma_sr = 1;
						mfp_gpip |= 0x20;
						fdc_status |= 0x1;
                        break;
					}
				}
				fdc_status |= 0x10;
                dma_sr = 1;
                break;
            case 0xf0:          /* WRITE TRACK */
                fdc_status |= 0x10;
                break;
            }
            if (disk[drives].head != fdc_track) {
                fdc_status |= 0x10;
            }
        } else {
            fdc_status |= 0x10; /* no drive selected */
        }
    }
    if (motor) {
        fdc_status |= 0x80;     /* motor on flag */
		fdc_motor=1;
	}
    if (!(fdc_status & 0x01)) { /* not busy */
        mfp_iprb |= (0x80 & mfp_ierb);  /* Request Interrupt */
        mfp_gpip &= ~0x20;
    }
}
