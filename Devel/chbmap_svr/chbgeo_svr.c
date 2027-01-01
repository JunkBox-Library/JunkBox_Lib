/**
@brief    GeoTIFF の標高データから，要求された範囲を切り出して返す TCP サーバ
@file     chbgeo_svr.c

「GET 経度 緯度 高さ 幅」の形式の要求を受け，32bit 実数の標高の配列を返す．接続元の制限は現在無効である（許可リストを読み込まない）．
*/

/*

*/

#include "chbgeo_svr.h"

#include <ctype.h>
#include <limits.h>
#include <math.h>


int     Vofd            = 0;
int     Wofd            = 0;
int     MaxIdleTime     = 300;

char*   MyIPaddr        = NULL;
char*   MyIPaddrNum     = NULL;
char*   ClIPaddr        = NULL;
char*   ClIPaddrNum     = NULL;

tList*  Allow_IPaddr    = NULL;

pid_t   RootPID         = 0;

char*   Hosts_Allow_File = "/usr/local/etc/chb_svr/hosts.allow";




/// 要求の中の数値を読む．数値でない，後ろに余分な文字がある，有限の値でない場合は FALSE
static int  get_request_value(Buffer buf, double* value)
{
    char* str = (char*)buf.buf;
    char* end = NULL;
    if (str==NULL) return FALSE;

    *value = strtod(str, &end);
    if (end==str || !isfinite(*value)) return FALSE;
    while (isspace((unsigned char)*end)) end++;         // 行末の改行など
    return *end=='\0';
}


/// 要求の中の整数を読む．小数点以下は切り捨てる．int で表現できない場合も FALSE
static int  get_request_int(Buffer buf, int* value)
{
    double val;
    if (!get_request_value(buf, &val)) return FALSE;
    if (val>=(double)INT_MAX+1.0 || val<=(double)INT_MIN-1.0) return FALSE;
    *value = (int)val;
    return TRUE;
}


int main(int argc, char** argv)
{
    int      i, j, cdlen;
    unsigned short  vport=0;
    struct sockaddr_in cl_addr;
    struct sigaction sa;

    Buffer conffile, imgfile, pidfile;

    // 引数処理
    conffile = make_Buffer(LNAME);
    imgfile  = make_Buffer(LNAME);
    pidfile  = make_Buffer(LNAME);

    for (i=1; i<argc; i++) {
        if (!strcmp(argv[i],"-f"))        {if (i!=argc-1) copy_s2Buffer(argv[i+1], &conffile);}
        else if (!strcmp(argv[i],"-i"))   {if (i!=argc-1) copy_s2Buffer(argv[i+1], &imgfile);}
        else if (!strcmp(argv[i],"-p"))   {if (i!=argc-1) vport = (unsigned short)atoi(argv[i+1]);}
        else if (!strcmp(argv[i],"-d"))   DebugMode = ON;
        else if (!strcmp(argv[i],"-pid")) {if (i!=argc-1) copy_s2Buffer(argv[i+1], &pidfile);}

    }

    if (vport==0) vport = SERVER_PORT;
    RootPID = getpid();

/*
    // 設定ファイルの読み込み
    //if (conffile.buf[0]=='\0') copy_s2Buffer(CONFIG_FILE, &conffile);
    //read_config_file((char*)conffile.buf);
    //free_Buffer(&conffile);
*/


/*
    // PIDファイルの作成
    if (pidfile.buf[0]!='\0') {
        FILE* fp = fopen((char*)pidfile.buf, "w");
        if (fp!=NULL) {
            fprintf(fp, "%d", (int)RootPID);
            fclose(fp);
        }
    }
    free_Buffer(&pidfile);

    // 接続許可・禁止ファイルの読み込み
    Allow_IPaddr = read_ipaddr_file(Hosts_Allow_File);
    if (Allow_IPaddr!=NULL) {
        DEBUG_MODE {
            print_message("[%d] CHB_SVR: readed access control list.\n", RootPID);
            print_address_in_list(stderr, Allow_IPaddr);
        }
        if (UseIntWebProxy) add_tList_node_str(Allow_IPaddr, "127.0.0.1", NULL);
    }
    else {
        DEBUG_MODE print_message("CHB_SVR: cannot read access contorol list. no access control.\n");
    }
*/

    // シグナルハンドリング
    sa.sa_handler = sigterm_process;
    sa.sa_flags   = 0;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGHUP,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    DEBUG_MODE set_sigseg_handler(NULL);    // Segmentation Falt check


    /////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // read TIFF file
    //
    TIFF_ifd*  ifd = NULL;
    TIFF_ifd** ptr_ifd = NULL;
    int data_type = 0;

    if (imgfile.buf==NULL) {
        print_message("ERROR: Image file is not specified!!\n");
        exit(1);
    }

    ptr_ifd = read_tiff_file(imgfile.buf);
    if (ptr_ifd==NULL) {
        print_message("ERROR: Is %s TIFF File?\n", imgfile.buf);
        exit(1);
    }

    int nn = 0;
    TIFF_ifd** ptr = ptr_ifd;
    while((*ptr)!=NULL) {
        ptr++;
        nn++;
    }

    if (nn!=1) {
        print_message("ERROR: not support this image number = %d\n", nn);
        free_TIFF_ifd_dem(ptr_ifd);
        exit(1);
    }

    print_tiff_ifd(stderr, *ptr_ifd, 20);
    print_message("\n");


    ifd = find_tiff_ifd(*ptr_ifd, TIFF_TAG_DEPTH);
    int depth = get_tiff_uint_field(ifd, 0);
    
    ifd = find_tiff_ifd(*ptr_ifd, TIFF_TAG_PIXEL);
    int dbyte = get_tiff_uint_field(ifd, 0);
    

    if (depth==32 && dbyte==1) {
        data_type = 1;
    }
    else if (depth==8 && dbyte==3) {
        data_type = 2;
    }
    else {
        print_message("ERROR: unknown data type.\n");
        free_TIFF_ifd_dem(ptr_ifd);
        exit(1);
    }


    /////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    if (data_type!=1) {
        print_message("ERROR: unsupported data type. type = %d\n", data_type);
        free_TIFF_ifd_dem(ptr_ifd);
        exit(1);
    }

    MSGraph* img = (MSGraph*)((*ptr_ifd)->ex_value);
    if (img==NULL || img->gp==NULL || img->depth!=32) {
        print_message("ERROR: no image data, or not supported TIFF format.\n");
        free_TIFF_ifd_dem(ptr_ifd);
        exit(1);
    }

    /////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // メインループ
    //
    DEBUG_MODE {
        print_message("CHB_SVR: start CHB Server Main Loop for TCP connection. Port = %d\n", vport);
        print_message("CHB_SVR: wait... GET lon lat height width\n");
    }

    Buffer buf = make_Buffer(RECVBUFSZ);
    Vofd = tcp_server_socket((int)vport);

    Loop {
        cdlen = sizeof(cl_addr);
        Wofd = accept_intr(Vofd, (struct sockaddr*)&cl_addr, (socklen_t*)&cdlen);
        if (Wofd<0) {
            //DEBUG_MODE print_message("[%d] CHB_SVR: ERROR: accept() error.\n", CrntPID);
            print_message("CHB_SVR: ERROR: accept() error [%s].\n", strerror(errno));
            exit(1);
        }

        ClIPaddr    = get_ipaddr(cl_addr.sin_addr);
        ClIPaddrNum = (char*)to_address_num4(ClIPaddr, 0);

        // IP Address check
        if (Allow_IPaddr!=NULL && !is_host_in_list(Allow_IPaddr, (unsigned char*)ClIPaddrNum, NULL)) {
            print_message("CHB_SVR: ERROR: not allowed access from [%s]\n", ClIPaddr);
            freeNull(ClIPaddr);
            freeNull(ClIPaddrNum);
            close(Wofd);
            Wofd = 0;
            continue;
        }

        int cc = tcp_recv_Buffer(Wofd, &buf);
        Buffer* rcv = cawk_Buffer_dim(buf, ' ');
        if (rcv!=NULL && rcv->state>=5) {
            if (!strcasecmp("GET", rcv[0].buf)) {
                double lon = 0.0, lat = 0.0;
                int   ysize = 0, xsize = 0;
                FSGraph alt;
                memset(&alt, 0, sizeof(FSGraph));

                if (get_request_value(rcv[1], &lon) && get_request_value(rcv[2], &lat) &&
                    get_request_int(rcv[3], &ysize) && get_request_int(rcv[4], &xsize)) {
                    DEBUG_MODE print_message("CHB_SVR: (lon, lat) = (%f, %f), (width, height) = (%d, %d)\n", lon, lat, xsize, ysize);
                    alt = get_terrain_altitude(*ptr_ifd, lon, lat, xsize, ysize);
                }
                float* data = make_altitude_data(alt);      // 要求が不正な場合は NULL
                if (data!=NULL) {
                    int len = alt.xs*alt.ys*(int)sizeof(float);      // make_altitude_data() が範囲を検査している
                    tcp_send(Wofd, (char*)data, len);
                    free(data);
                }
                else {
                    tcp_send_mesgln(Wofd, "ERROR");
                }
                free_FSGraph(&alt);
            }
            else {
                tcp_send_mesgln(Wofd, "ERROR");
            }
        }
        else {
            tcp_send_mesgln(Wofd, "ERROR");
        }

        del_Buffer_dim(&rcv);


        freeNull(ClIPaddr);
        freeNull(ClIPaddrNum);
        close(Wofd);
        Wofd = 0;
    }


    // not reachable
    socket_close(Vofd);
    Vofd = 0;
    freeNull(MyIPaddr); 

    exit(0);
}




/// 標高の配列 alt を，送信用の 32bit 実数の配列にする（ホストのバイト順）．要 free()．alt にデータが無い場合，大きさ（バイト）が int を超える場合，メモリ不足の場合は NULL
float*  make_altitude_data(FSGraph alt)
{
    if (alt.state!=JBXL_NORMAL || alt.gp==NULL || alt.xs<=0 || alt.ys<=0) return NULL;
    if (alt.xs>INT_MAX/(int)sizeof(float)/alt.ys) return NULL;

    int i, sz = alt.xs*alt.ys;
    float* data = (float*)malloc(sz*sizeof(float));
    if (data==NULL) return NULL;
    for (i=0; i<sz; i++) data[i] = (float)alt.gp[i];

    return data;
}



/**
標高データから，要求された範囲を切り出す．

@param  ifd    標高データの IFD．画素は 32bit 実数
@param  lon    左上の経度
@param  lat    左上の緯度
@param  xsize  幅（画素）．1 ～ 標高データの幅
@param  ysize  高さ（画素）．1 ～ 標高データの高さ
@return 標高の配列．要 free_FSGraph()．成功すれば state は JBXL_NORMAL．範囲が不正な場合と失敗した場合は負数で，gp は NULL
*/
FSGraph get_terrain_altitude(TIFF_ifd* ifd, double lon, double lat, int xsize, int ysize)
{
    TIFF_ifd* ptr = NULL;
    FSGraph   alt;
    MSGraph*  mp = (MSGraph*)(ifd->ex_value);

    memset(&alt, 0, sizeof(FSGraph));
    alt.state = -1;
    if (mp==NULL || mp->gp==NULL) return alt;

    ptr= find_tiff_ifd(ifd, TIFF_TAG_WIDTH);
    int width = get_tiff_uint_field(ptr, 0);

    ptr = find_tiff_ifd(ifd, TIFF_TAG_HEIGHT);
    int height = get_tiff_uint_field(ptr, 0);

    if (width>mp->xs || height>mp->ys) return alt;      // 画像のデータと合わない

    ptr= find_tiff_ifd(ifd, TIFF_TAG_GEO_PXL_SCALE);
    if (ptr==NULL) return alt;
    double dlon = get_tiff_double_field(ptr, 0);
    double dlat = get_tiff_double_field(ptr, 1);

    ptr = find_tiff_ifd(ifd, TIFF_TAG_GEO_TIEPOINT);
    if (ptr==NULL) return alt;
    double mpxo = get_tiff_double_field(ptr, 0);
    double mpyo = get_tiff_double_field(ptr, 1);
    double lono = get_tiff_double_field(ptr, 3);
    double lato = get_tiff_double_field(ptr, 4);

    if (xsize<=0 || ysize<=0 || xsize>width || ysize>height) return alt;

    double px =  (lon - lono)/dlon + mpxo;
    double py = -(lat - lato)/dlat + mpyo;
    if (!(px>-1.0 && px<width && py>-1.0 && py<height)) return alt;     // int に変換できない値と NaN を除く

    int mpxs = (int)px;
    int mpys = (int)py;

    if (mpxs>=0 && mpxs<=width-xsize && mpys>=0 && mpys<=height-ysize) {

        alt = make_FSGraph(xsize, ysize, 1);
        if (alt.gp==NULL) return alt;

        int i, j;
        for (j=0; j<ysize; j++) {
            int jj = j*xsize;
            size_t yy = (size_t)(mpys+j)*mp->xs;
            for (i=0; i<xsize; i++) {
                int ii = jj + i;
                size_t xx = yy + mpxs + i;
                unsigned int bits;          // 画素はファイルのバイト順のまま
                float value;
                memcpy(&bits, mp->gp + xx*sizeof(float), sizeof(bits));
                if (TIFF_Swap_Flag) bits = (unsigned int)swapl(bits);
                memcpy(&value, &bits, sizeof(value));
                alt.gp[ii] = value;
            }
        }
    }
    
    return alt;
}










//////////////////////////////////////////////////////////////////////////
// プログラムの終了
//
void  sigterm_process(int sig)
{  
    DEBUG_MODE print_message("SIGTERM_PROCESS: sigterm_process is called.\n");

    // Socket
    if (Wofd>0) socket_close(Wofd);
    if (Vofd>0) socket_close(Vofd);
    Wofd = 0;
    Vofd = 0;

    exit(sig);
}




