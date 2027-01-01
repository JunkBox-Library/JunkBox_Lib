/**
@brief    標高データの TCP サーバ chbgeo_svr の定数，グローバル変数，関数の宣言
@file     chbgeo_svr.h
*/

/**
*/

#ifndef  __CHBGEO_SVR_H_
#define  __CHBGEO_SVR_H_


#ifdef HAVE_CONFIG_H
    #include "config.h"
#endif


#include "xtools.h"

#include "gdata.h"
#include "tiff_tool.h"
#include "jpeg_tool.h"


#define  SERVER_PORT  8081




//////////////////////////////////////////////////////////////////////////

extern int      Vofd, Wofd;
extern int      MaxIdleTime;

extern char*    Hosts_Allow_File;
extern tList*   Allow_IPaddr;

extern char*    MyIPaddr;
extern char*    MyIPaddrNum;
extern char*    ClIPaddr;
extern char*    ClIPaddrNum;






//////////////////////////////////////////////////////////////////////////
// Functions

// sig term
void    sigterm_process(int signal);
float*  make_altitude_data(FSGraph alt);
FSGraph get_terrain_altitude(TIFF_ifd* ifd, double lngs, double lats, int xsize, int ysize);


#endif


