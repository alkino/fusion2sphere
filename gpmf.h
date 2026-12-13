#ifndef FUSION2SPHERE_GPMF_H
#define FUSION2SPHERE_GPMF_H

/*
	Minimal reader for the GoPro Fusion factory calibration stored as GPMF
	(GoPro Metadata Format, KLV encoded) in the APP6 "GoPro\0" segment of
	the original Fusion JPEG photos (both GF front and GB back files carry
	the same block, with the calibration of both lenses).

	Devices / keys used:
	  "Geometry Calibrations": ANGX ANGY ANGZ (degrees), SHFX SHFY SHFZ (mm),
	                           CALW CALH CAPW CAPH
	  "Front Lens", "Back Lens": POLY (4 coefficients), CTRX, CTRY

	Interpretation (see README):
	  r(theta) = p0*theta + p1*theta^2 + p2*theta^3 + p3*theta^4 (pixels,
	  theta = angle from the optical axis in radians), optical centre
	  (width/2, height/2 - CTRY) with a top-left origin, y down.
*/

#define GPMF_FRONT 0
#define GPMF_BACK  1

typedef struct {
	double poly[4];      // POLY p0..p3
	double ctrx,ctry;    // CTRX, CTRY (pixels)
	int found;           // TRUE if POLY and CTRY were found
} GPMF_LENS;

typedef struct {
	int width,height;    // JPEG dimensions (from the SOF marker)
	GPMF_LENS lens[2];   // GPMF_FRONT, GPMF_BACK
	double ang[3];       // ANGX, ANGY, ANGZ (degrees)
	double shf[3];       // SHFX, SHFY, SHFZ (mm), informative only
	int calw,calh;       // CALW, CALH (0 if absent)
	int capw,caph;       // CAPW, CAPH (0 if absent)
	int foundgeometry;   // TRUE if ANGX/ANGY/ANGZ were found
} GPMF_CALIBRATION;

/*
	Read the calibration of a Fusion JPEG.
	Returns 1 on success. On failure returns 0 and writes a readable message
	in err (errlen bytes). Partial results (e.g. only one lens) are reported
	through the found/foundgeometry flags; a failure is returned only when
	the file cannot be read or contains no usable GPMF calibration at all.
*/
int GPMF_ReadCalibration(const char *fname,GPMF_CALIBRATION *cal,char *err,int errlen);

#endif
