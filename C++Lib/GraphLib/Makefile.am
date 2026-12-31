#
#
#

AM_CFLAGS = -fPIC -W -Wall -I../BasicLib/Lib  -I../BasicLib -I../MathLib
AM_CFLAGS += @DEBUG@ -DCPLUSPLUS

AM_CFLAGS += -Wno-class-memaccess


SRC  = gheader.c Jpeg2KTool.cpp Jpeg2KTool2.cpp Gdata.cpp ExGdata.cpp Gio.cpp Gmt.cpp Graph.cpp Morph.cpp Thinning.cpp JpegTool.cpp
SRC += TgaTool.cpp PngTool.cpp
SRC += TiffTool.cpp
SRC += image_check.c


CC  = g++

AM_CXXFLAGS = $(AM_CFLAGS)


lib_LIBRARIES = libgraphpp.a 

libgraphpp_a_SOURCES = $(SRC)
$(libgraphpp_a_OBJECTS): | gheader.c image_check.c


all:
	ln -sf $(lib_LIBRARIES) libgraph++.a


clean:
	-rm -f *.o *~ gheader.* image_check.* *.a


clean_deps: 
	-rm -rf .deps 


gheader.c:
	ln -sf  ../../gLib/gheader.h .
	ln -sf  ../../gLib/gheader.c gheader.c

image_check.c:
	ln -sf  ../../gLib/image_check.h .
	ln -sf  ../../gLib/image_check.c image_check.c


