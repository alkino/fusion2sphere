CC = gcc
CFLAGS = -Wall -O3 
INCLUDES = 
LFLAGS = 
LIBS = -ljpeg -lm

OBJS = fusion2sphere.o bitmaplib.o gpmf.o

all: fusion2sphere

fusion2sphere: $(OBJS)
	$(CC) $(INCLUDES) $(CFLAGS) -o fusion2sphere $(OBJS) $(LFLAGS) $(LIBS) 

fusion2sphere.o: fusion2sphere.c fusion2sphere.h gpmf.h
	$(CC) $(INCLUDES) $(CFLAGS) -c fusion2sphere.c

bitmaplib.o: bitmaplib.c bitmaplib.h
	$(CC) $(INCLUDES) $(CFLAGS) -c bitmaplib.c

gpmf.o: gpmf.c gpmf.h
	$(CC) $(INCLUDES) $(CFLAGS) -c gpmf.c

# Debugging aid: print the factory calibration of Fusion photos
gpmfdump: gpmfdump.c gpmf.o gpmf.h
	$(CC) $(INCLUDES) $(CFLAGS) -o gpmfdump gpmfdump.c gpmf.o

clean:
	rm -rf core fusion2sphere gpmfdump gpmf.o $(OBJS)