/*
	gpmfdump: print the GoPro Fusion factory calibration read from the GPMF
	metadata of one or more photos (debugging aid for gpmf.c).
	Usage: gpmfdump photo.jpg [photo.jpg ...]
*/

#include <stdio.h>
#include "gpmf.h"

int main(int argc,char **argv)
{
	GPMF_CALIBRATION c;
	char err[512];
	int i,l,status = 0;

	if (argc < 2) {
		fprintf(stderr,"Usage: %s photo.jpg [photo.jpg ...]\n",argv[0]);
		return(1);
	}
	for (i=1;i<argc;i++) {
		if (!GPMF_ReadCalibration(argv[i],&c,err,sizeof(err))) {
			fprintf(stderr,"%s\n",err);
			status = 1;
			continue;
		}
		printf("%s: %d x %d\n",argv[i],c.width,c.height);
		if (c.foundgeometry)
			printf("  Geometry Calibrations: ANGX %.17g ANGY %.17g ANGZ %.17g\n"
			       "                         SHFX %.17g SHFY %.17g SHFZ %.17g\n"
			       "                         CALW %d CALH %d CAPW %d CAPH %d\n",
				c.ang[0],c.ang[1],c.ang[2],c.shf[0],c.shf[1],c.shf[2],c.calw,c.calh,c.capw,c.caph);
		else
			printf("  Geometry Calibrations: missing\n");
		for (l=0;l<2;l++) {
			if (c.lens[l].found)
				printf("  %s: POLY %.17g %.17g %.17g %.17g CTRX %.17g CTRY %.17g\n",l == GPMF_FRONT ? "Front Lens" : "Back Lens ",
					c.lens[l].poly[0],c.lens[l].poly[1],c.lens[l].poly[2],c.lens[l].poly[3],c.lens[l].ctrx,c.lens[l].ctry);
			else
				printf("  %s: missing\n",l == GPMF_FRONT ? "Front Lens" : "Back Lens ");
		}
	}
	return(status);
}
