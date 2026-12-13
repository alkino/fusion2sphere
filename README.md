# fusion2sphere

Takes two raw GoPro Fusion frames (for front and back camera) and converts them to a single equirectangular projection.

## READ BEFORE YOU BEGIN

* the resulting image frames from fusion2sphere will not have any metadata. fusion2sphere is used in our gopro2frames code which will take care of creating frames from GoPro Fusion videos with metadata, see: https://github.com/trek-view/gopro2frames
* If you want to convert the dual Fusion videos from fisheyes to a single equirectangular video (not frames), [you can follow the steps in this blog post to do so](https://www.trekview.org/blog/2022/using-ffmpeg-process-gopro-fusion-fisheye/). The `.pgm` files described later in this post are required for this.
* Supporting blog posts that describe the fusion2sphere design decisions:
	* [Part 1](https://www.trekview.org/blog/2021/gopro-fusion-fisheye-stitching-part-1/)
	* [Part 2](https://www.trekview.org/blog/2021/gopro-fusion-fisheye-stitching-part-2/)
	* [Part 3](https://www.trekview.org/blog/2021/gopro-fusion-fisheye-stitching-part-3/)
	* [Part 4](https://www.trekview.org/blog/2022/gopro-fusion-fisheye-stitching-part-4/)
* If you're using a GoPro Max, [check out max2sphere](https://github.com/trek-view/max2sphere).

## Installation

The fusion2sphere command line utility should build out of the box on Linux using the simple Makefile provided. The only external dependency is the standard jpeg library (libjpeg), the lib and include directories need to be on the gcc build path. The same applies to MacOS except Xcode and command line tools need to be installed.

```shell
$ git clone https://github.com/trek-view/fusion2sphere
$ make -f Makefile
$ @SYSTEM_PATH/fusion2sphere
```

Where `@SYSTEM_PATH` is full route to repo and fusion2sphere command, e.g.

```shell
/Users/dgreenwood/Documents/repos/trek-view/fusion2sphere/fusion2sphere
```

### Note for Mac M1 Chip users

I ran into a few issues with my new Mac with an M1 chop that required a slightly different Makefile (because homebrew directory issues finding installed files, specifically `fatal error: 'jpeglib.h' file not found`).

```shell
$ git clone https://github.com/trek-view/fusion2sphere
$ cd fusion2sphere
$ make -f Makefile-MacM1
$ @SYSTEM_PATH/fusion2sphere
```

## Usage

### Preparation

This script is designed to be used with frames.

If using video mode (not photos) you will first need to convert both `.mp4` videos to frames and then pass the two corresponding frames to the script.

You can use ffmpeg to split your `mp4` videos into frames (below at a rate of 1 FPS).

```
$ ffmpeg -i FRVIDEO1.mp4 -r 1 -q:v 1 FR/img%d.jpg 
$ ffmpeg -i BKVIDEO2.mp4 -r 1 -q:v 1 BK/img%d.jpg 
```

### Lighting issues

This script does not normalise for different lighting levels (apeture settings) on each lens.

You can see an example of the light/dark effect this leads to in our examples.

![](testframes/18mp/single/STITCHED/G075169.jpg)

Therefore, you might want to proprocess frames to normalise lighting levels between front/back images.

### Script

```shell
$ fusion2sphere [options] FRONT BACK PARAM.txt
```

Variables:

* `FRONT`: path to single front image / path to directory of front images
* `BACK`: path to single back image / path to directory of back images
* `PARAM.txt` correct parameter text file for image size (mode used on Fusion)
	* 18mp = `parameter-examples/photo-mode.txt`
	* 5.2k = `parameter-examples/video-5_2k-mode.txt`
	* 3k = `parameter-examples/video-3k-mode.txt`

Options:

* `-w` n: sets the output image size, default: 4096
* `-a` n: sets antialiasing level, default: 2
* `-b` n: longitude width for blending, default: no blending
* `-q` n: blend power, default: linear
* `-e` n: optimise over n random steps
* `-p` n n n: range search aperture, center and rotations, default: 10 20 5
* `-f` flag needs two images one from front and second from back.
* `-o` flag outputs the final image.
* `-d`: debug mode
* `-r`: create remap filters for ffmpeg ([see this post for more on how these are used](https://www.trekview.org/blog/2022/using-ffmpeg-process-gopro-fusion-fisheye/))
* `-c`: use the factory calibration stored by the camera in the photos (GPMF metadata) instead of the lens values of the parameter file; `PARAM.txt` then becomes optional (see below)

### Factory calibration (`-c`)

Every original GoPro Fusion photo (both the `GF` front and the `GB` back file) carries the factory calibration of *that* camera in its GoPro metadata (GPMF, JPEG APP6 `GoPro` segment): a lens polynomial and optical centre for each lens, and the exact rotation between the two lenses. With `-c`, fusion2sphere reads it and uses it instead of the generic linear model (`RADIUS`/`CENTER`/`FOV`) and the plain 180° turn of the back lens. Seams align much better, typically 0.3–0.4° instead of 0.6–2° median misalignment on our test photos, because each camera's lenses differ slightly from the generic parameter files.

```shell
$ fusion2sphere -c -b 5 -w 5760 -f testframes/18mp/single/FR/GF075169.JPG testframes/18mp/single/BK/GB075169.JPG -o testframes/18mp/single/STITCHED/G075169.jpg
```

* The parameter file is optional. If one is given it is still read, but its lens values (`RADIUS`, `CENTER`, `FOV`, `ROTATE*`, `HFLIP`, `VFLIP`) are not used.
* Model: a ray at angle θ (radians) from the optical axis lands at radius `r(θ) = p0·θ + p1·θ² + p2·θ³ + p3·θ⁴` pixels (`POLY`) from the optical centre `(width/2, height/2 − CTRY)` (top-left origin). The back lens is placed with the full rotation given by `ANGX`, `ANGY`, `ANGZ` (`Geometry Calibrations`). The distance between the two lenses (`SHFX/Y/Z`, about 37 mm) is ignored, as in the rest of fusion2sphere: objects are assumed far away, so very close objects still show some parallax at the seam. `CTRX` is not used.
* The geometry and front lens are read from the front photo and the back lens from the back photo (the camera writes the same block, with both lenses, in both files; if one file has no metadata the other is used). A warning is printed if the two files hold different calibrations.
* Directory mode (`-x`/`-g`/`-h`): the calibration is read for every pair. The lookup table is only recomputed when the calibration changes (e.g. photos from two cameras in the same folder); it is cached as `f_gpmf<signature>_....data` in the current directory, separately from the tables of the parameter-file mode.
* `-r` writes the ffmpeg remap `.pgm` files with the same model.
* `-e` (optimisation) cannot be combined with `-c`.
* The calibration is only present in the original photos. Frames extracted from videos with ffmpeg, or images re-saved by other software, do not have it: fusion2sphere stops with an error message, use the parameter files for them. (Whether the Fusion video files carry the same calibration has not been tested.)
* Without `-c`, the behaviour and the output are unchanged.
* `make gpmfdump` builds a small tool that prints the calibration found in photos: `./gpmfdump GF075169.JPG GB075169.JPG`.

#### Examples (MacOS)

##### Use a GoPro Fusion 18mp photo(s)

**Single image**

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -b 5 -w 5760 -f testframes/18mp/single/FR/GF075169.JPG testframes/18mp/single/BK/GB075169.JPG -o testframes/18mp/single/STITCHED/G075169.jpg parameter-examples/photo-mode.txt
```

**Generate `.pgm` files for ffmpeg**

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -r -b 5 -w 5760 -f testframes/18mp/single/FR/GF075169.JPG testframes/18mp/single/BK/GB075169.JPG -o testframes/18mp/single/STITCHED/G075169.jpg parameter-examples/photo-mode.txt
```

**Directory of images**

_Note: directories image names will be sorted in ascending order for pairing. (g) is the start number of image and (h) is the end number of image_

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -b 5 -w 5760 -g 075169 -h 075171 -x testframes/18mp/directory/FR/GF%06d.jpg testframes/18mp/directory/BK/GB%06d.jpg -o testframes/18mp/directory/STITCHED/G%06d parameter-examples/photo-mode.txt
```

##### Use a GoPro Fusion 5.2k video frame(s)

**Single image**

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -b 5 -w 5228 -f testframes/5_2k/single/FR/GPFR7152_img1.jpg testframes/5_2k/single/BK/GPBK7152_img1.jpg -o testframes/5_2k/single/STITCHED/GP7152.jpg parameter-examples/video-5_2k-mode.txt
```

**Generate `.pgm` files for ffmpeg**

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -r -b 5 -w 5228 -f testframes/5_2k/single/FR/GPFR7152_img1.jpg testframes/5_2k/single/BK/GPBK7152_img1.jpg -o testframes/5_2k/single/STITCHED/GP7152.jpg parameter-examples/video-5_2k-mode.txt
```

**Directory of images**

_Note: directories image names will be sorted in ascending order for pairing.(g) is the start number of image and (h) is the end number of image_

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -b 5 -w 5228 -g 1 -h 5 -x testframes/5_2k/directory/FR/GPFR7152_img%01d.jpg testframes/5_2k/directory/BK/GPBK7152_img%01d.jpg -o testframes/5_2k/directory/STITCHED/GP7152_img%01d.jpg parameter-examples/video-5_2k-mode.txt
```

##### Use a GoPro Fusion 3k video frame(s)

**Single image**

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -b 5 -w 3072 -f testframes/3k/single/FR/GPFR0003_img1.jpg testframes/3k/single/BK/GPBK0003_img1.jpg -o testframes/3k/single/STITCHED/GP0003.jpg parameter-examples/video-3k-mode.txt
```

**Generate `.pgm` files for ffmpeg**

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -r -b 5 -w 3072 -f testframes/3k/single/FR/GPFR0003_img1.jpg testframes/3k/single/BK/GPBK0003_img1.jpg -o testframes/3k/single/STITCHED/GP0003.jpg parameter-examples/video-3k-mode.txt
```

**Directory of images**

_Note: directories image names will be sorted in ascending order for pairing.(g) is the start number of image and (h) is the end number of image_

```shell
$ /Users/dgreenwood/fusion2sphere/fusion2sphere -b 5 -w 3072 -g 1 -h 5 -x testframes/3k/directory/FR/GPFR0003_img%01d.jpg testframes/3k/directory/BK/GPBK0003_img%01d.jpg -o testframes/3k/directory/STITCHED/GPFR0003_img%01d.jpg parameter-examples/video-3k-mode.txt
```

## License

[Apache 2.0](/LICENSE).