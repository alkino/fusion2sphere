/*
	Minimal, dependency free reader for the GoPro Fusion factory calibration
	stored as GPMF in the APP6 "GoPro\0" segment of the Fusion JPEG photos.
	See gpmf.h for the keys that are extracted.

	GPMF KLV layout: 4 byte key (FourCC), 1 byte type (0 = nested container),
	1 byte structure size, 2 byte big endian repeat count, then
	size*repeat bytes of big endian data padded to a multiple of 4 bytes.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gpmf.h"

#define GPMF_MAXKEYS 32
#define GPMF_MAXVALS 16

typedef struct {
	char key[5];
	int nvals;                      // values in the first sample
	double vals[GPMF_MAXVALS];
} GPMF_ITEM;

typedef struct {
	char name[64];
	int nitems;
	GPMF_ITEM items[GPMF_MAXKEYS];
} GPMF_DEVICE;

// Keys we keep, all others are ignored
static const char *wanted[] = {
	"ANGX","ANGY","ANGZ","SHFX","SHFY","SHFZ","CALW","CALH","CAPW","CAPH",
	"POLY","CTRX","CTRY",NULL
};

static int IsWanted(const unsigned char *k)
{
	int i;
	for (i=0;wanted[i]!=NULL;i++)
		if (memcmp(k,wanted[i],4) == 0)
			return(1);
	return(0);
}

static unsigned int BE16(const unsigned char *p) { return((p[0] << 8) | p[1]); }
static unsigned long long BE(const unsigned char *p,int n)
{
	unsigned long long v = 0;
	int i;
	for (i=0;i<n;i++)
		v = (v << 8) | p[i];
	return(v);
}

/*
	Size in bytes of one value of a GPMF numeric type, 0 if not numeric/unsupported
*/
static int TypeSize(char t)
{
	switch (t) {
	case 'b': case 'B': return(1);
	case 's': case 'S': return(2);
	case 'l': case 'L': case 'f': return(4);
	case 'd': case 'j': case 'J': return(8);
	}
	return(0);
}

static double Decode(const unsigned char *p,char t)
{
	unsigned long long u;
	union { unsigned int i; float f; } uf;
	union { unsigned long long i; double d; } ud;

	switch (t) {
	case 'b': return((double)(signed char)p[0]);
	case 'B': return((double)p[0]);
	case 's': return((double)(short)BE16(p));
	case 'S': return((double)BE16(p));
	case 'l': return((double)(int)BE(p,4));
	case 'L': return((double)(unsigned int)BE(p,4));
	case 'f': uf.i = (unsigned int)BE(p,4); return((double)uf.f);
	case 'd': ud.i = BE(p,8); return(ud.d);
	case 'j': u = BE(p,8); return((double)(long long)u);
	case 'J': return((double)BE(p,8));
	}
	return(0);
}

/*
	Walk a KLV buffer, recursing into nested containers.
	SCAL (if present in a stream) is applied to the numeric values that follow
	it in the same container, as in the GPMF specification. None of the
	calibration streams of the Fusion carry a SCAL, so for them this is a no-op
	(and matches fusion360/gpmf.py, which does not apply SCAL).
*/
static void Walk(const unsigned char *buf,long len,GPMF_DEVICE *dev)
{
	long j = 0,n;
	int structsize,repeat,tsize,per,k,nscal = 0;
	double scal[GPMF_MAXVALS];
	char type;
	GPMF_ITEM *it;

	while (j + 8 <= len) {
		const unsigned char *key = buf + j;
		type = (char)buf[j+4];
		structsize = buf[j+5];
		repeat = BE16(buf+j+6);
		n = (long)structsize * repeat;
		if (j + 8 + n > len)            // truncated, stop
			break;
		const unsigned char *data = buf + j + 8;

		if (type == 0) {
			Walk(data,n,dev);
		} else if (type == 'c') {
			if (memcmp(key,"DVNM",4) == 0 && dev->name[0] == '\0') {
				k = n < (long)sizeof(dev->name)-1 ? (int)n : (int)sizeof(dev->name)-1;
				memcpy(dev->name,data,k);
				dev->name[k] = '\0';
				while (k > 0 && dev->name[k-1] == '\0') k--;  // strip padding
			}
		} else if ((tsize = TypeSize(type)) > 0) {
			per = structsize / tsize;                    // values per sample
			if (per < 1) per = 1;
			if (per > GPMF_MAXVALS) per = GPMF_MAXVALS;
			if (per * tsize > n) per = (int)(n / tsize);
			if (memcmp(key,"SCAL",4) == 0) {
				nscal = (int)(n / tsize);
				if (nscal > GPMF_MAXVALS) nscal = GPMF_MAXVALS;
				for (k=0;k<nscal;k++)
					scal[k] = Decode(data+k*tsize,type);
			} else if (IsWanted(key) && dev->nitems < GPMF_MAXKEYS && per > 0) {
				// Keep only the first sample of the first occurrence
				for (k=0;k<dev->nitems;k++)
					if (memcmp(dev->items[k].key,key,4) == 0)
						break;
				if (k == dev->nitems) {
					it = &dev->items[dev->nitems++];
					memcpy(it->key,key,4);
					it->key[4] = '\0';
					it->nvals = per;
					for (k=0;k<per;k++) {
						it->vals[k] = Decode(data+k*tsize,type);
						if (nscal == 1 && scal[0] != 0)
							it->vals[k] /= scal[0];
						else if (nscal > 1 && k < nscal && scal[k] != 0)
							it->vals[k] /= scal[k];
					}
				}
			}
		}
		j += 8 + ((n + 3) / 4) * 4;
	}
}

static GPMF_ITEM *Find(GPMF_DEVICE *d,const char *key)
{
	int i;
	for (i=0;i<d->nitems;i++)
		if (strcmp(d->items[i].key,key) == 0)
			return(&d->items[i]);
	return(NULL);
}

static int Get1(GPMF_DEVICE *d,const char *key,double *v)
{
	GPMF_ITEM *it = Find(d,key);
	if (it == NULL || it->nvals < 1)
		return(0);
	*v = it->vals[0];
	return(1);
}

/*
	Merge one device into the calibration, first value of each key wins
	(several devices with the same name are merged, as in gpmf.py)
*/
static void Store(GPMF_DEVICE *d,GPMF_CALIBRATION *cal,int *seen)
{
	int i,l;
	double v;
	GPMF_ITEM *it;
	const char *g[3] = {"ANGX","ANGY","ANGZ"},*s[3] = {"SHFX","SHFY","SHFZ"};

	if (strcmp(d->name,"Geometry Calibrations") == 0) {
		for (i=0;i<3;i++) {
			if (!(seen[0] & (1<<i)) && Get1(d,g[i],&v)) { cal->ang[i] = v; seen[0] |= 1<<i; }
			if (!(seen[0] & (8<<i)) && Get1(d,s[i],&v)) { cal->shf[i] = v; seen[0] |= 8<<i; }
		}
		if (cal->calw == 0 && Get1(d,"CALW",&v)) cal->calw = (int)v;
		if (cal->calh == 0 && Get1(d,"CALH",&v)) cal->calh = (int)v;
		if (cal->capw == 0 && Get1(d,"CAPW",&v)) cal->capw = (int)v;
		if (cal->caph == 0 && Get1(d,"CAPH",&v)) cal->caph = (int)v;
		cal->foundgeometry = ((seen[0] & 7) == 7);
		return;
	}
	if (strcmp(d->name,"Front Lens") == 0)
		l = GPMF_FRONT;
	else if (strcmp(d->name,"Back Lens") == 0)
		l = GPMF_BACK;
	else
		return;
	if (!(seen[1+l] & 1) && (it = Find(d,"POLY")) != NULL && it->nvals >= 4) {
		for (i=0;i<4;i++)
			cal->lens[l].poly[i] = it->vals[i];
		seen[1+l] |= 1;
	}
	if (!(seen[1+l] & 2) && Get1(d,"CTRY",&v)) { cal->lens[l].ctry = v; seen[1+l] |= 2; }
	if (!(seen[1+l] & 4) && Get1(d,"CTRX",&v)) { cal->lens[l].ctrx = v; seen[1+l] |= 4; }
	cal->lens[l].found = ((seen[1+l] & 3) == 3);
}

/*
	Locate the APP6 "GoPro\0" segment and the frame size in the JPEG header.
	Returns the segment content (malloc'ed, starting with "GoPro\0") or NULL.
*/
static unsigned char *ReadSegment(FILE *fptr,long *seglen,int *width,int *height)
{
	unsigned char hdr[4],*seg = NULL,*buf;
	long len;

	*width = *height = 0;
	*seglen = 0;
	if (fread(hdr,1,2,fptr) != 2 || hdr[0] != 0xFF || hdr[1] != 0xD8)
		return(NULL);
	for (;;) {
		if (fread(hdr,1,2,fptr) != 2 || hdr[0] != 0xFF)
			break;
		while (hdr[1] == 0xFF)                       // fill bytes
			if (fread(hdr+1,1,1,fptr) != 1)
				return(seg);
		if (hdr[1] == 0xD9 || hdr[1] == 0xDA)        // EOI, start of scan
			break;
		if (hdr[1] == 0x01 || (hdr[1] >= 0xD0 && hdr[1] <= 0xD7))
			continue;                                // markers without length
		if (fread(hdr+2,1,2,fptr) != 2)
			break;
		len = (long)BE16(hdr+2) - 2;
		if (len < 0)
			break;
		if ((hdr[1] == 0xE6 && seg == NULL) || hdr[1] == 0xC0 || hdr[1] == 0xC1 || hdr[1] == 0xC2) {
			if ((buf = malloc(len > 0 ? len : 1)) == NULL || fread(buf,1,len,fptr) != (size_t)len) {
				free(buf);
				break;
			}
			if (hdr[1] == 0xE6) {
				if (len >= 6 && memcmp(buf,"GoPro\0",6) == 0) {
					seg = buf;
					*seglen = len;
				} else {
					free(buf);
				}
			} else {
				if (len >= 5) {
					*height = BE16(buf+1);
					*width  = BE16(buf+3);
				}
				free(buf);
			}
		} else if (fseek(fptr,len,SEEK_CUR) != 0) {
			break;
		}
	}
	return(seg);
}

int GPMF_ReadCalibration(const char *fname,GPMF_CALIBRATION *cal,char *err,int errlen)
{
	FILE *fptr;
	unsigned char *seg,*start = NULL;
	long seglen,i,j,n;
	int seen[3] = {0,0,0};
	GPMF_DEVICE dev;

	memset(cal,0,sizeof(GPMF_CALIBRATION));
	err[0] = '\0';

	if ((fptr = fopen(fname,"rb")) == NULL) {
		snprintf(err,errlen,"cannot open \"%s\"",fname);
		return(0);
	}
	seg = ReadSegment(fptr,&seglen,&cal->width,&cal->height);
	fclose(fptr);
	if (seg == NULL) {
		snprintf(err,errlen,"\"%s\": no GoPro GPMF metadata (JPEG APP6 \"GoPro\" segment) found; "
			"the calibration is only present in the original Fusion photos (GF/GB files), "
			"not in re-encoded images or frames extracted with ffmpeg",fname);
		return(0);
	}

	// The device list starts at the first DEVC
	for (i=6;i+4<=seglen;i++) {
		if (memcmp(seg+i,"DEVC",4) == 0) {
			start = seg + i;
			break;
		}
	}
	if (start != NULL) {
		n = seglen - (start - seg);
		j = 0;
		while (j + 8 <= n) {
			long size = (long)start[j+5] * BE16(start+j+6);
			if (j + 8 + size > n)
				break;
			if (memcmp(start+j,"DEVC",4) == 0 && start[j+4] == 0) {
				memset(&dev,0,sizeof(dev));
				Walk(start+j+8,size,&dev);
				Store(&dev,cal,seen);
			}
			j += 8 + ((size + 3) / 4) * 4;
		}
	}
	free(seg);

	if (!cal->foundgeometry && !cal->lens[0].found && !cal->lens[1].found) {
		snprintf(err,errlen,"\"%s\": the GoPro metadata contains no Fusion lens calibration "
			"(\"Geometry Calibrations\", \"Front Lens\", \"Back Lens\"); is this a GoPro Fusion photo?",fname);
		return(0);
	}
	return(1);
}
