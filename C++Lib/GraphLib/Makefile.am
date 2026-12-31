#
#
#

AM_CFLAGS = -fPIC -W -Wall -I../BasicLib/Lib  -I../BasicLib -I../MathLib
AM_CFLAGS += @DEBUG@ -DCPLUSPLUS

AM_CFLAGS += -Wno-class-memaccess -Wno-missing-field-initializers
#AM_CFLAGS += -Wno-stringop-overflow -Wno-stringop-truncation
#AM_CFLAGS += -Wno-format-truncation -Wno-tautological-compare


SRC  = Jpeg2KTool.cpp Jpeg2KTool2.cpp Gdata.cpp ExGdata.cpp Gio.cpp Gmt.cpp Graph.cpp Morph.cpp Thinning.cpp JpegTool.cpp
SRC += TgaTool.cpp PngTool.cpp TiffTool.cpp

CSRC  = gLib/gdata.c gLib/gdebug.c gLib/gheader.c gLib/gio.c gLib/gmt.c gLib/graph.c gLib/image_check.c gLib/jp2k_tool.c gLib/jp2k_tool2.c 
CSRC += gLib/jpeg_tool.c gLib/openX.c gLib/png_tool.c gLib/shape_file.c gLib/tiff_tool.c gLib/window.c


CC  = g++

AM_CXXFLAGS = $(AM_CFLAGS)


lib_LIBRARIES = libgraphpp.a 

libgraphpp_a_SOURCES = $(CSRC) $(SRC)



gLib/gdata.c:
	cd gLib && make


all:
	ln -sf $(lib_LIBRARIES) libgraph++.a


clean:
	-rm -f *.o *~ *.a
	-(cd gLib && make clean)


clean_deps: 
	-rm -rf .deps 

#
#
#


