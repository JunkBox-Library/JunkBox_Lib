#
#
#

AM_CFLAGS = -fPIC -W -Wall -I../BasicLib/Lib  -I../BasicLib -I../MathLib
AM_CFLAGS += @DEBUG@ -DCPLUSPLUS

AM_CFLAGS += -Wno-class-memaccess
#AM_CFLAGS += -Wno-stringop-overflow -Wno-stringop-truncation
#AM_CFLAGS += -Wno-format-truncation -Wno-tautological-compare


SRC  = Jpeg2KTool.cpp Jpeg2KTool2.cpp Gdata.cpp ExGdata.cpp Gio.cpp Gmt.cpp Graph.cpp Morph.cpp Thinning.cpp JpegTool.cpp
SRC += TgaTool.cpp PngTool.cpp TiffTool.cpp

CSRC = gheader.c image_check.c


CC  = g++

AM_CXXFLAGS = $(AM_CFLAGS)


lib_LIBRARIES = libgraphpp.a 

libgraphpp_a_SOURCES = $(CSRC) $(SRC)



gLib/image_check.c:
	cd gLib && make


all:
	ln -sf $(lib_LIBRARIES) libgraph++.a


clean:
	-rm -f *.o *~ *.a
	-(cd gLib && make clean)


clean_deps: 
	-rm -rf .deps 


gheader.c:
	ln -sf  ../../gLib/gheader.h .
	ln -sf  ../../gLib/gheader.c gheader.c

image_check.c:
	ln -sf  ../../gLib/image_check.h .
	ln -sf  ../../gLib/image_check.c image_check.c



#
#
#


