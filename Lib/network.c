//
/** 
@brief   TCP/UDP のソケットの作成，接続，送受信と，ホスト名・IP アドレスの変換 (IPv4/IPv6)
@file
@author  Fumi.Iseki (C)

タイムアウト付きの受信と送信の待機，使用できるポートの検索，自分の IP アドレスとネットマスクの取得も行う．
Windows では使用前に init_network()，終了時に cleanup_network() を呼び出す．暗号化通信は ssl_tool にある．
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif


#include "network.h"
#include <ctype.h>
#include <limits.h>
#include <time.h>


static unsigned char*  _get_ipaddr_num(const char* hostname, int family, int flags);
static void  _prefix_to_netmask(int prefix, unsigned char* mask, int len);
static int   _parse_netmask(const char* str, unsigned char* mask, int family);
static int   _getaddrinfo_port(const char* hostname, int port, int family, int socktype, struct addrinfo** address);
static void  _move_addrinfo_to_head(struct addrinfo** address, struct addrinfo* ap);
static int   _server_socket(int port, int socktype, int opt, const void* optval, int optlen, int backlog, struct addrinfo** sv_addr, int family);
static int   _bind_socket(int sofd, struct addrinfo* address);
static int   _open_socket(int family, int type, int protocol);
static int   _set_nonblock(int sock);


//////////////////////////////////////////////////////////////////////////////////
// for WinSock
//

#ifdef WIN32
WSADATA WsaData;
#endif


/**
int  init_network(void)

ネットワークの使用を開始する．Windows では WSAStartup() を呼び出す．Windows 以外では何もしない．
Windows では，他のネットワーク関数を使う前に呼び出し，終了時に cleanup_network() を呼び出すこと．

@retval 0     成功
@retval 0以外 失敗．WSAStartup() のエラー番号
*/
int  init_network(void)
{
    int ret = 0;

#ifdef WIN32
    // for 10093 エラー
    ret = WSAStartup(MAKEWORD(2,0), &WsaData);
    if (ret!=0) WSACleanup();
#endif

    return ret;
}


/// ネットワークの使用を終了する．Windows では WSACleanup() を呼び出す．Windows 以外では何もしない．
void  cleanup_network(void)
{
#ifdef WIN32
    WSACleanup();
#endif
}



/////////////////////////////////////////////////////////////////////////////////////////////
// Berkeley Socket
//

#ifdef WIN32
/*
static int  _socket_to_int(SOCKET sock)

SOCKET を int に変換する．INVALID_SOCKET と，int で表せない値の場合は -1 を返す．
int で表せない場合は，切り詰めた値では閉じることもできないので，元の値のまま閉じる．
*/
static int  _socket_to_int(SOCKET sock)
{
    if (sock==INVALID_SOCKET) return -1;
    if (sock>(SOCKET)INT_MAX) {
        closesocket(sock);
        return -1;
    }
    return (int)sock;
}
#endif


/**
static int  _open_socket(int family, int type, int protocol)

socket() を呼び出す．失敗した場合は -1 を返す．0 は有効なソケット記述子である．
*/
static int  _open_socket(int family, int type, int protocol)
{
#ifdef WIN32
    return _socket_to_int(socket(family, type, protocol));
#else
    return socket(family, type, protocol);
#endif
}


/**
static int  _set_nonblock(int sock)

ソケットをノンブロックに設定する．set_nonblock_socket() と違い，失敗が分かる．失敗してもソケットは閉じない．

@retval 0   成功
@retval -1  失敗
*/
static int  _set_nonblock(int sock)
{
#ifdef WIN32
    u_long val = 1;
    if (ioctlsocket(sock, FIONBIO, &val)!=0) return -1;
#else
    int val = fcntl(sock, F_GETFL, 0);
    if (val<0) return -1;
    if (fcntl(sock, F_SETFL, val | O_NONBLOCK)<0) return -1;
#endif
    return 0;
}


/**
static int  _getaddrinfo_port(const char* hostname, int port, int family, int socktype, struct addrinfo** address)

ポート番号の範囲 (0-65535) を確認してから getaddrinfo() を呼び出す．

hostname が NULL で family が AF_UNSPEC の場合（サーバ，バインド用），WIN32 では IPv6 の候補を IPv4 の候補より前に並べる．
同じファミリーの中の順番は変えない．WIN32 以外では getaddrinfo() が返す順番のままである．

@param      hostname  ホスト名．NULL の場合は任意のアドレス
@param      port      ポート番号
@param      family    プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)
@param      socktype  SOCK_STREAM/SOCK_DGRAM
@param[out] address   候補のリスト．要 freeaddrinfo()．失敗した場合は NULL

@retval 0      成功．候補が 1個以上ある．
@retval 0以外  失敗
*/
static int  _getaddrinfo_port(const char* hostname, int port, int family, int socktype, struct addrinfo** address)
{
    int   err;
    char* str;
    struct addrinfo hints;

    *address = NULL;
    if (port<0 || port>USHRT_MAX) return EAI_SERVICE;

    memset(&hints, 0, sizeof(struct addrinfo));
    hints.ai_family   = family;
    hints.ai_flags    = AI_PASSIVE;     // 任意のIPアドレスの接続を許す設定．hostname が NULL でない場合は無視される．
    hints.ai_socktype = socktype;

    str = itostr_ts(port);
    if (str==NULL) return EAI_MEMORY;
    err = getaddrinfo(hostname, str, &hints, address);
    free(str);
    if (err!=0) {
        *address = NULL;
        return err;
    }
    if (*address==NULL) return EAI_NONAME;

#ifdef WIN32
    if (hostname==NULL && family==AF_UNSPEC) {
        struct addrinfo*  ap   = *address;
        struct addrinfo*  ipv6 = NULL;
        struct addrinfo*  othr = NULL;
        struct addrinfo** tl6  = &ipv6;
        struct addrinfo** tlo  = &othr;
        while (ap!=NULL) {
            if (ap->ai_family==AF_INET6) {
                *tl6 = ap;
                tl6  = &(ap->ai_next);
            }
            else {
                *tlo = ap;
                tlo  = &(ap->ai_next);
            }
            ap = ap->ai_next;
        }
        *tlo = NULL;
        *tl6 = othr;
        *address = ipv6;
    }
#endif

    return 0;
}


/**
static void  _move_addrinfo_to_head(struct addrinfo** address, struct addrinfo* ap)

リスト中の ap を先頭に移す．udp_recv(), udp_send() 等は先頭の要素を使用するので，実際に使用した候補を先頭にする．
*/
static void  _move_addrinfo_to_head(struct addrinfo** address, struct addrinfo* ap)
{
    struct addrinfo* pp = *address;

    if (pp==ap) return;
    while (pp!=NULL && pp->ai_next!=ap) pp = pp->ai_next;
    if (pp==NULL) return;

    pp->ai_next = ap->ai_next;
    ap->ai_next = *address;
    *address = ap;
}


/**
static int  _server_socket(int port, int socktype, int opt, const void* optval, int optlen, int backlog, struct addrinfo** sv_addr, int family)

サーバソケットを作る関数の本体．候補を順番に試し，最初に成功したものを返す．失敗した候補のソケットは閉じる．@n
全ての候補が失敗した場合は，最後の候補のエラーを返す．

@param  port     ポート番号．マイナスの場合は ノンブロックとなる．
@param  socktype SOCK_STREAM/SOCK_DGRAM
@param  opt      オプションの種類．0以下の場合は設定しない．
@param  optval   オプションデータ
@param  optlen   optval の長さ
@param  backlog  listen() の引数．0以下の場合は listen() を呼び出さない．
@param  sv_addr  NULL でない場合は addrinfo のリストが返る．先頭が使用した候補である．要 freeaddrinfo(*sv_addr)．失敗した場合は NULL
@param  family   プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)
*/
static int  _server_socket(int port, int socktype, int opt, const void* optval, int optlen, int backlog, struct addrinfo** sv_addr, int family)
{
    int    sofd, err, ret;
    int    nonblock = FALSE;
    struct addrinfo* address;
    struct addrinfo* ap;

    if (sv_addr!=NULL) *sv_addr = NULL;
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    if (port<0) {
        if (port<-USHRT_MAX) return JBXL_NET_INFO_ERROR;
        nonblock = TRUE;
        port = -port;
    }

    err = _getaddrinfo_port(NULL, port, family, socktype, &address);
    if (err!=0) return JBXL_NET_INFO_ERROR;

    sofd = -1;
    ret  = JBXL_NET_SOCKET_ERROR;
    for (ap=address; ap!=NULL; ap=ap->ai_next) {
        sofd = _open_socket(ap->ai_family, ap->ai_socktype, ap->ai_protocol);
        if (sofd<0) {
            ret = JBXL_NET_SOCKET_ERROR;
            continue;
        }

        err = 0;
        if (nonblock) {
            err = _set_nonblock(sofd);
            if (err<0) ret = JBXL_NET_OPTION_ERROR;
        }
        if (err>=0 && opt>0) {
            #ifdef WIN32
                err = setsockopt(sofd, SOL_SOCKET, opt, (const char*)optval, optlen);
            #else
                err = setsockopt(sofd, SOL_SOCKET, opt, optval, optlen);
            #endif
            if (err<0) ret = JBXL_NET_OPTION_ERROR;
        }
        if (err>=0) {
            err = bind(sofd, ap->ai_addr, (int)ap->ai_addrlen);
            if (err<0) ret = JBXL_NET_BIND_ERROR;
        }
        if (err>=0 && backlog>0) {
            err = listen(sofd, backlog);
            if (err<0) ret = JBXL_NET_LISTEN_ERROR;
        }
        if (err>=0) break;

        socket_close(sofd);
        sofd = -1;
    }

    if (sofd<0) {
        freeaddrinfo(address);
        return ret;
    }

    if (sv_addr!=NULL) {
        _move_addrinfo_to_head(&address, ap);
        *sv_addr = address;
    }
    else freeaddrinfo(address);

    return sofd;
}


/**
static int  _bind_socket(int sofd, struct addrinfo* address)

既存のソケットに，候補を順番にバインドする．ソケットとファミリーの異なる候補は失敗するので，次の候補を試す．

@retval 0   成功
@retval -1  全ての候補が失敗
*/
static int  _bind_socket(int sofd, struct addrinfo* address)
{
    struct addrinfo* ap;

    for (ap=address; ap!=NULL; ap=ap->ai_next) {
        if (bind(sofd, ap->ai_addr, (int)ap->ai_addrlen)==0) return 0;
    }
    return -1;
}


/**
int  _udp_server_socket(int port, struct addrinfo** sv_addr, int family) 

IPv4/IPv6 の UDPサーバソケットを作り,接続待ち状態になる．

この関数内で呼び出されるネットワーク関数: socket(), bind()

@param  port    ポート番号
@param  sv_addr addrinfo 構造体へのポインタへのポインタが返る．要 freeaddrinfo(*sv_addr)
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR  ソケットが作成できなかった．
@retval JBXL_NET_BIND_ERROR    バインドに失敗．
@retval JBXL_NET_INFO_ERROR    ホスト情報の取得に失敗．
*/
int  _udp_server_socket(int port, struct addrinfo** sv_addr, int family) 
{
    // TIME_WAIT しない設定．
    int lg = 1;

    return _server_socket(port, SOCK_DGRAM, SO_REUSEADDR, &lg, sizeof(lg), 0, sv_addr, family);
}


/**
int  _udp_server_socket_setopt(int port, int opt, const void* optval, int optlen, struct addrinfo** sv_addr, int family) 

IPv4/IPv6 の UDPサーバソケットを作り,接続待ち状態になる．オプションの指定（setsockopt）が可能．

この関数内で呼び出されるネットワーク関数: socket(), setsockopt(), bind()

@param  port    ポート番号
@param  opt     オプションの種類
@param  optval  オプションデータ
@param  optlen  optval の長さ
@param  sv_addr addrinfo 構造体へのポインタへのポインタが返る．要 freeaddrinfo(*sv_addr)
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR   ソケットが作成できなかった．
@retval JBXL_NET_OPTION_ERROR   オプションの設定に失敗．
@retval JBXL_NET_BIND_ERROR     バインドに失敗．
@retval JBXL_NET_INFO_ERROR     ホスト情報の取得に失敗．
*/
int  _udp_server_socket_setopt(int port, int opt, const void* optval, int optlen, struct addrinfo** sv_addr, int family) 
{
    return _server_socket(port, SOCK_DGRAM, opt, optval, optlen, 0, sv_addr, family);
}


/**
int  _udp_client_socket(char* hostname, int port, struct addrinfo** sv_addr, int family)

UDPのクライアントソケットを作る．
正常終了した場合, *sv_addrにサーバの情報が格納される．

この関数内で呼び出されるネットワーク関数: socket(), getaddrinfo()

@param  hostname サーバ名
@param  port     サーバポート番号
@param  sv_addr  addrinfo 構造体へのポインタへのポインタが返る．要 freeaddrinfo(*sv_addr)
@param  family   プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                 複数の候補がある場合は，getaddrinfo() が返す順番で，成功するまで試みる．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR  ソケットが作成できなかった．
@retval JBXL_NET_INFO_ERROR    ホスト情報の取得に失敗．
*/
int  _udp_client_socket(char* hostname, int port, struct addrinfo** sv_addr, int family)
{
    int    sofd, err;
    struct addrinfo* ap;
 
    if (sv_addr==NULL) return JBXL_NET_INFO_ERROR;
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    err = _getaddrinfo_port(hostname, port, family, SOCK_DGRAM, sv_addr);
    if (err!=0) return JBXL_NET_INFO_ERROR;

    sofd = -1;
    for (ap=*sv_addr; ap!=NULL; ap=ap->ai_next) {
        sofd = _open_socket(ap->ai_family, ap->ai_socktype, ap->ai_protocol);
        if (sofd>=0) break;
    }
    if (sofd<0) {
        freeaddrinfo(*sv_addr);
        *sv_addr = NULL;
        return JBXL_NET_SOCKET_ERROR;
    }

    _move_addrinfo_to_head(sv_addr, ap);
    return sofd;
}


/**
int  _udp_bind(int sofd, int port, int family) 

UDPソケットにポートをバインドする．

@param  sofd    バインドするソケットの記述子．
@param  port    ポート番号
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_BIND_ERROR   バインドに失敗．
@retval JBXL_NET_INFO_ERROR   ホスト情報の取得に失敗．
*/
int  _udp_bind(int sofd, int port, int family) 
{
    int    err;
    struct addrinfo* address;
 
    if (sofd<0) return sofd;
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    err = _getaddrinfo_port(NULL, port, family, SOCK_DGRAM, &address);
    if (err!=0) return JBXL_NET_INFO_ERROR;

    err = _bind_socket(sofd, address);
    freeaddrinfo(address);
    if (err<0) {
        socket_close(sofd);
        return JBXL_NET_BIND_ERROR;
    }

    return sofd;
}


/**
int  _udp_bind_setopt(int sofd, int port, int opt, const void* optval, int optlen, int family) 

IPv4/IPv6 のUDPソケットにポートをバインドする．オプションの指定（setsockopt）が可能．

@param  sofd    バインドするソケットの記述子．
@param  port    ポート番号
@param  opt     オプションの種類
@param  optval  オプションデータ
@param  optlen  optval の長さ
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_OPTION_ERROR  オプションの設定に失敗．
@retval JBXL_NET_BIND_ERROR    バインドに失敗．
@retval JBXL_NET_INFO_ERROR    ホスト情報の取得に失敗．
 */
int  _udp_bind_setopt(int sofd, int port, int opt, const void* optval, int optlen, int family) 
{
    int    err;
    struct addrinfo* address;
 
    if (sofd<0) return sofd;
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    if (opt>0) {
        #ifdef WIN32
            err = setsockopt(sofd, SOL_SOCKET, opt, (const char*)optval, optlen);
        #else
            err = setsockopt(sofd, SOL_SOCKET, opt, optval, optlen);
        #endif
        if (err<0) {
            socket_close(sofd);
            return JBXL_NET_OPTION_ERROR;
        } 
    }

    err = _getaddrinfo_port(NULL, port, family, SOCK_DGRAM, &address);
    if (err!=0) {
        socket_close(sofd);
        return JBXL_NET_INFO_ERROR;
    }

    err = _bind_socket(sofd, address);
    freeaddrinfo(address);
    if (err<0) {
        socket_close(sofd);
        return JBXL_NET_BIND_ERROR;
    }

    return sofd;
}


/**
int  _tcp_server_socket(int port, int family)

IPv4/IPv6 のTCPのサーバソケットを作り，リッスンにより接続要求を受けられる状態にする．@n
この関数に続いて accept()関数を呼ぶ事により,実際の接続待ち状態となる．

この関数内で呼び出されるネットワーク関数は socket(), bind(), listen()

@param  port    ポート番号．マイナスの場合は ノンブロックとなる．
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR  ソケットが作成できなかった．
@retval JBXL_NET_BIND_ERROR    バインドに失敗．
@retval JBXL_NET_INFO_ERROR    ホスト情報の取得に失敗．
@retval JBXL_NET_LISTEN_ERROR  リッスンに失敗．
*/
int  _tcp_server_socket(int port, int family) 
{
    // TIME_WAIT しない設定．
    int lg = 1;

    return _server_socket(port, SOCK_STREAM, SO_REUSEADDR, &lg, sizeof(lg), 10, NULL, family);
}


/**
int  _tcp_server_socket_setopt(int port, int opt, const void* optval, int optlen, int family) 

IPv4/IPv6 のTCPのサーバソケットを作り，リッスンにより接続要求を受けられる状態にする．@n
この関数に続いて accept()関数を呼ぶ事により,実際の接続待ち状態となる．
オプションの指定（setsockopt）が可能．

この関数内で呼び出されるネットワーク関数は socket(), setsockopt(), bind(), listen()

@param  port    ポート番号．マイナスの場合は ノンブロックとなる．
@param  opt     オプションの種類
@param  optval  オプションデータ
@param  optlen  optval の長さ
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR  ソケットが作成できなかった．
@retval JBXL_NET_OPTION_ERROR  オプションの設定に失敗．
@retval JBXL_NET_BIND_ERROR    バインドに失敗．
@retval JBXL_NET_INFO_ERROR    ホスト情報の取得に失敗．
@retval JBXL_NET_LISTEN_ERROR  リッスンに失敗．
*/
int  _tcp_server_socket_setopt(int port, int opt, const void* optval, int optlen, int family) 
{
    return _server_socket(port, SOCK_STREAM, opt, optval, optlen, 10, NULL, family);
}


/**
int  _tcp_server_bind(int port, int family) 

IPv4/IPv6 のTCPのサーバのソケット記述子を作り，バインドする．
tcp_server_socket() との違いは listen()関数を呼び出さない点にある．

この関数内で呼び出されるネットワーク関数: socket(), bind()

@param  port    ポート番号．
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR  ソケットが作成できなかった．
@retval JBXL_NET_BIND_ERROR    バインドに失敗．
@retval JBXL_NET_INFO_ERROR    ホスト情報の取得に失敗．
*/
int  _tcp_server_bind(int port, int family) 
{
    // TIME_WAIT しない設定．
    int lg = 1;

    return _server_socket(port, SOCK_STREAM, SO_REUSEADDR, &lg, sizeof(lg), 0, NULL, family);
}


/**
int  _tcp_server_bind_setopt(int port, int opt, const void* optval, int optlen, int family) 

IPv4/IPv6 のTCPのサーバのソケット記述子を作り，バインドする．オプションの指定（setsockopt）が可能．
tcp_server_socket() との違いは listen()関数を呼び出さない点にある．

この関数内で呼び出されるネットワーク関数: socket(), setsockopt(), bind()

@param  port    ポート番号
@param  opt     オプションの種類
@param  optval  オプションデータ
@param  optlen  optval の長さ
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR  ソケットが作成できなかった．
@retval JBXL_NET_OPTION_ERROR  オプションの設定に失敗．
@retval JBXL_NET_BIND_ERROR    バインドに失敗．
@retval JBXL_NET_INFO_ERROR    ホスト情報の取得に失敗．
 */
int  _tcp_server_bind_setopt(int port, int opt, const void* optval, int optlen, int family) 
{
    return _server_socket(port, SOCK_STREAM, opt, optval, optlen, 0, NULL, family);
}


/**
int  _tcp_client_socket(char* hostname, int port, int family) 

IPv4/IPv6 のTCPのクライアントソケットを作り，サーバに接続する．@n
タイムアウトは無い．候補が複数ある場合は，最大で（OS の接続のタイムアウト時間×候補の数）だけ待つことがある．

この関数内で呼び出されるネットワーク関数: socket(), getaddrinfo(), connect()

@param  hostname サーバ名
@param  port     サーバポート番号
@param  family   プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                 複数の候補がある場合は，getaddrinfo() が返す順番で，成功するまで試みる．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR   ソケットが作成できなかった．
@retval JBXL_NET_INFO_ERROR     ホスト情報の取得に失敗．
@retval JBXL_NET_CONNECT_ERROR  接続に失敗．
 */
int  _tcp_client_socket(char* hostname, int port, int family) 
{
    int    sofd, err, ret;
    struct addrinfo* address;
    struct addrinfo* ap;
 
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    err = _getaddrinfo_port(hostname, port, family, SOCK_STREAM, &address);
    if (err!=0) return JBXL_NET_INFO_ERROR;

    ret = JBXL_NET_SOCKET_ERROR;
    for (ap=address; ap!=NULL; ap=ap->ai_next) {
        sofd = _open_socket(ap->ai_family, ap->ai_socktype, ap->ai_protocol);
        if (sofd<0) {
            ret = JBXL_NET_SOCKET_ERROR;
            continue;
        }

        err = connect(sofd, ap->ai_addr, (int)ap->ai_addrlen);
        if (err>=0) {
            freeaddrinfo(address);
            return sofd;
        }
        ret = JBXL_NET_CONNECT_ERROR;
        socket_close(sofd);
    }

    freeaddrinfo(address);
    return ret;
}


/**
int  _tcp_client_bind_socket(char* hostname, int sport, int cport, int family)  

IPv4/IPv6 のTCPのクライアントソケットを作り，サーバに接続する．

この関数内で呼び出されるネットワーク関数: socket(), bind(), getaddrinfo(), connect()

@param  hostname サーバ名
@param  sport    サーバポート番号
@param  cport    自分のポート番号
@param  family   プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                 複数の候補がある場合は，getaddrinfo() が返す順番で，成功するまで試みる．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_SOCKET_ERROR   ソケットが作成できなかった．
@retval JBXL_NET_BIND_ERROR     バインドに失敗．
@retval JBXL_NET_INFO_ERROR     ホスト情報の取得に失敗．
@retval JBXL_NET_CONNECT_ERROR  接続に失敗．
 */
int  _tcp_client_bind_socket(char* hostname, int sport, int cport, int family)  
{
    int    sofd, err, ret;
    struct addrinfo* address;
    struct addrinfo* local;
    struct addrinfo* ap;
 
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    err = _getaddrinfo_port(hostname, sport, family, SOCK_STREAM, &address);
    if (err!=0) return JBXL_NET_INFO_ERROR;

    ret = JBXL_NET_SOCKET_ERROR;
    for (ap=address; ap!=NULL; ap=ap->ai_next) {
        // 自分側は，接続先の候補と同じファミリーにする
        err = _getaddrinfo_port(NULL, cport, ap->ai_family, SOCK_STREAM, &local);
        if (err!=0) {
            ret = JBXL_NET_INFO_ERROR;
            continue;
        }

        sofd = _open_socket(ap->ai_family, ap->ai_socktype, ap->ai_protocol);
        if (sofd<0) {
            freeaddrinfo(local);
            ret = JBXL_NET_SOCKET_ERROR;
            continue;
        }

        err = _bind_socket(sofd, local);
        freeaddrinfo(local);
        if (err<0) ret = JBXL_NET_BIND_ERROR;
        else {
            err = connect(sofd, ap->ai_addr, (int)ap->ai_addrlen);
            if (err>=0) {
                freeaddrinfo(address);
                return sofd;
            }
            ret = JBXL_NET_CONNECT_ERROR;
        }
        socket_close(sofd);
    }

    freeaddrinfo(address);
    return ret;
}


/**
int  _tcp_bind(int sofd, int port, int family)  

IPv4/IPv6 のTCPソケットにポートをバインドする．

@param  sofd    バインドするソケットの記述子．
@param  port    ポート番号
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_BIND_ERROR   バインドに失敗．
@retval JBXL_NET_INFO_ERROR   ホスト情報の取得に失敗．
*/
int  _tcp_bind(int sofd, int port, int family)  
{
    int    err;
    struct addrinfo* address;
 
    if (sofd<0) return sofd;
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    err = _getaddrinfo_port(NULL, port, family, SOCK_STREAM, &address);
    if (err!=0) {
        socket_close(sofd);
        return JBXL_NET_INFO_ERROR;
    }

    err = _bind_socket(sofd, address);
    freeaddrinfo(address);
    if (err<0) {
        socket_close(sofd);
        return JBXL_NET_BIND_ERROR;
    }

    return sofd;
}


/**
int  _tcp_bind_setopt(int sofd, int port, int opt, const void* optval, int optlen, int family)

IPv4/IPv6 のTCPソケットにポートをバインドする．オプションの指定（setsockopt）が可能．

@param  sofd    バインドするソケットの記述子．
@param  port    ポート番号
@param  opt     オプションの種類
@param  optval  オプションデータ
@param  optlen  optval の長さ
@param  family  プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                AF_UNSPEC の場合は先ずIPv6で試み，不可ならIPv4で試みる（WIN32 以外では getaddrinfo() が返す順番で試みる）．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_OPTION_ERROR   オプションの設定に失敗．
@retval JBXL_NET_BIND_ERROR     バインドに失敗．
@retval JBXL_NET_INFO_ERROR     ホスト情報の取得に失敗．
*/
int  _tcp_bind_setopt(int sofd, int port, int opt, const void* optval, int optlen, int family)
{
    int    err;
    struct addrinfo* address;
 
    if (sofd<0) return sofd;
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    if (opt>0) {
        #ifdef WIN32
            err = setsockopt(sofd, SOL_SOCKET, opt, (const char*)optval, optlen);
        #else
            err = setsockopt(sofd, SOL_SOCKET, opt, optval, optlen);
        #endif
        if (err<0) {
            socket_close(sofd);
            return JBXL_NET_OPTION_ERROR;
        } 
    }

    err = _getaddrinfo_port(NULL, port, family, SOCK_STREAM, &address);
    if (err!=0) {
        socket_close(sofd);
        return JBXL_NET_INFO_ERROR;
    }

    err = _bind_socket(sofd, address);
    freeaddrinfo(address);
    if (err<0) {
        socket_close(sofd);
        return JBXL_NET_BIND_ERROR;
    }

    return sofd;
}


/*
int  _tcp_connect(int sofd, char* hostname, int port, int family) 

IPv4/IPv6 のTCPのクライアントソケットを通して，サーバに接続する．

この関数内で呼び出される関数: getaddrinfo(), connect()

@param  sofd     ソケット記述子
@param  hostname サーバ名
@param  port     サーバポート番号
@param  family   プロトコルファミリー（AF_INET/AF_INET6/AF_UNSPEC)． 
                 getaddrinfo() が返す最初の候補にだけ接続する．ソケットとファミリーを合わせること．

@retval 0以上  作成されたソケット記述子．
@retval JBXL_NET_INFO_ERROR      ホスト情報の取得に失敗．
@retval JBXL_NET_CONNECT_ERROR   接続に失敗．
 */
int  _tcp_connect(int sofd, char* hostname, int port, int family) 
{
    int    err;
    struct addrinfo* address;
 
    if (sofd<0) return JBXL_NET_CONNECT_ERROR;          // 0 は有効なソケット記述子
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    err = _getaddrinfo_port(hostname, port, family, SOCK_STREAM, &address);
    if (err!=0) {
        socket_close(sofd);
        return JBXL_NET_INFO_ERROR;
    }

    err = connect(sofd, address->ai_addr, (int)address->ai_addrlen);
    freeaddrinfo(address);
    if (err<0) {
        socket_close(sofd);
        return JBXL_NET_CONNECT_ERROR;
    }

    return 0;
}


/**
int  accept_intr(int sock, struct sockaddr* cl_addr, socklen_t* cdlen)

accept()でブロック中に割り込みが掛かって，accept()が失敗で終了しても
再施行できるようにするためのラッパー関数 (for Solaris)

@param  sock    ソケット
@param  cl_addr ソケットの情報が入る sockaddr 構造体へのポインタ
@param  cdlen   sockaddr 構造体（*cl_addr）のサイズ

@retval  0以上  accept() で作成されたソケット記述子．
@retval -1      エラー．
 */
int accept_intr(int sock, struct sockaddr* cl_addr, socklen_t* cdlen)
{
#ifdef WIN32
    SOCKET sofd;

    // エラーの原因は errno ではなく WSAGetLastError() で分かる
    do {
        sofd = accept(sock, cl_addr, cdlen);
    } while (sofd==INVALID_SOCKET && WSAGetLastError()==WSAEINTR);

    return _socket_to_int(sofd);
#else
    int nsofd = 0;

    do {
        nsofd = accept(sock, cl_addr, cdlen);
    } while (nsofd==-1 && errno==EINTR);

    //if (nsofd<0) Error("accept_intr");

    return nsofd;
#endif
}


/**
int  socket_close(int sofd)

未送信のデータを破棄して，ソケットを完全に閉じる．

@attention fork() した場合，親プロセスで socket_close()すると，子プロセスのソケットにも影響を及ぼす．

@param  sofd   クローズしたいソケット記述子を指定．

@retval  1以上 最後に受信したバイト数
@retval  0     正常切断．
@retval -1     エラー
*/
int  socket_close(int sofd)
{
    int  err = -1;

    if (sofd>=0) {
        #ifdef WIN32
            err = shutdown(sofd, 2);
            closesocket(sofd);
        #else
            err = shutdown(sofd, SHUT_RDWR);
            close(sofd);
        #endif
    }
    return err;
}


/**
int   set_nonblock_socket(int sock)

ソケットをノンブロッキングモードにする．
@param  sock  ソケット記述子
@return sock．設定の失敗は通知しない
*/
int   set_nonblock_socket(int sock)
{
#ifdef WIN32
    u_long val = 1;
    ioctlsocket(sock, FIONBIO, &val);
#else
    int val = fcntl(sock, F_GETFL, 0);
    if (val>=0) fcntl(sock, F_SETFL, val | O_NONBLOCK);
#endif
    return sock;
}


/**
int   set_block_socket(int sock)

ソケットをブロッキングモードにする．
@param  sock  ソケット記述子
@return sock．設定の失敗は通知しない
*/
int   set_block_socket(int sock)
{
#ifdef WIN32
    u_long val = 0;
    ioctlsocket(sock, FIONBIO, &val);
#else
    int val = fcntl(sock, F_GETFL, 0);
    if (val>=0) fcntl(sock, F_SETFL, val & ~O_NONBLOCK);
#endif
    return sock;
}



////////////////////////////////////////////////////////////////////////////////////////
// Valid Sockets
//

/// 0 〜 range-1 の乱数．OS の乱数源を使い，使えない場合だけ rand() を使う．
static int  _random_offset(int range)
{
    unsigned int r;
    if (range<=0) return 0;
    if (!get_random_bytes(&r, (int)sizeof(r))) r = (unsigned int)rand();
    return (int)(r % (unsigned int)range);
}


/**
int  get_valid_udp_socket(int min, int max, unsigned short* port)

min ～ max の中から使えるポート番号を探して，UDP のサーバソケットを作る．
乱数で決めた番号から順に，範囲内の番号を一回りするまで試す．

@param       min   ポート番号の下限．0以上
@param       max   ポート番号の上限．min 以上 65535 以下
@param[out]  port  使用したポート番号．ソケットを作れなかった場合は 0

@retval 0以上            ソケット記述子．0 も有効な記述子なので，失敗の判定は負数で行うこと．
@retval JBXL_ARGS_ERROR  引数が不正（*port は変更しない）
@retval その他の負数     使えるポートが無い．最後に試した udp_server_socket() の戻り値
*/
int  get_valid_udp_socket(int min, int max, unsigned short* port)
{
    int  i, sock, range;

    if (port==NULL || min<0 || max<min || max>USHRT_MAX) return JBXL_ARGS_ERROR;

    range = max - min + 1;
    *port = _random_offset(range) + min;

    i = 1;
    sock = udp_server_socket((int)*port, NULL);
    while(sock<0 && i<range) {
        *port = *port==max ? min : *port+1;
        sock = udp_server_socket((int)*port, NULL);
        i++;
    }

    if (sock<0) *port = 0;

    return sock;
}


/**
int  get_valid_tcp_server_socket(int min, int max, unsigned short* port)

min ～ max の中から使えるポート番号を探して，TCP のサーバソケットを作る．
探し方，引数，戻り値は get_valid_udp_socket() と同じ（最後に試した tcp_server_socket() の戻り値を返す）．

@param       min   ポート番号の下限．0以上
@param       max   ポート番号の上限．min 以上 65535 以下
@param[out]  port  使用したポート番号．ソケットを作れなかった場合は 0
@return ソケット記述子．失敗した場合は負数．
*/
int  get_valid_tcp_server_socket(int min, int max, unsigned short* port)
{
    int  i, sock, range;

    if (port==NULL || min<0 || max<min || max>USHRT_MAX) return JBXL_ARGS_ERROR;

    range = max - min + 1;
    *port = _random_offset(range) + min;

    i = 1;
    sock = tcp_server_socket((int)*port);
    while(sock<0 && i<range) {
        *port = *port==max ? min : *port+1;
        sock = tcp_server_socket((int)*port);
        i++;
    }

    if (sock<0) *port = 0;

    return sock;
}


/**
int  get_valid_tcp_client_socket(int min, int max, char* hname, unsigned short sport, unsigned short* cport)

min ～ max の中から使える自分側のポート番号を探して，サーバ hname:sport へ TCP で接続する．
接続に失敗した場合も次のポート番号で試すので，サーバに接続できない場合は範囲内の番号の数だけ接続を繰り返す．

@param       min    自分側のポート番号の下限．0以上
@param       max    自分側のポート番号の上限．min 以上 65535 以下
@param       hname  接続するサーバのホスト名または IPアドレス
@param       sport  接続するサーバのポート番号
@param[out]  cport  使用した自分側のポート番号．接続できなかった場合は 0

@return 接続したソケット記述子．失敗した場合は負数（JBXL_ARGS_ERROR または tcp_client_bind_socket() の戻り値）．
*/
int  get_valid_tcp_client_socket(int min, int max, char* hname, unsigned short sport, unsigned short* cport)
{
    int  i, sock, range;

    if (cport==NULL || min<0 || max<min || max>USHRT_MAX) return JBXL_ARGS_ERROR;

    range  = max - min + 1;
    *cport = _random_offset(range) + min;

    i = 1;
    sock = tcp_client_bind_socket(hname, (int)sport, (int)*cport);
    while(sock<0 && i<range) {
        *cport = *cport==max ? min : *cport+1;
        sock = tcp_client_bind_socket(hname, (int)sport, (int)*cport);
        i++;
    }

    if (sock<0) *cport = 0;

    return sock;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////
// Communication
// 

/**
int  udp_recv(int sock, char* rmsg, int size, struct addrinfo* sv_addr)

recvform() をラッピングした関数．UDPデータを受信する．

@param  sock    ソケット記述子
@param  rmsg    受信用データバッファ．関数内で初期化される．
@param  size    データバッファのサイズ
@param  sv_addr サーバの情報が格納された addrinfo 構造体へのポインタ．

@retval 1以上  受信したバイト数．
@retval 0      正常切断．
@retval JBXL_NET_RECV_ERROR  失敗
@retval JBXL_ARGS_ERROR      不正な引数
*/
int  udp_recv(int sock, char* rmsg, int size, struct addrinfo* sv_addr)
{
    int cc;
    socklen_t cadlen;

    if (sv_addr==NULL) return JBXL_ARGS_ERROR;

    cadlen = (int)sv_addr->ai_addrlen;
    memset(rmsg, 0, size);
    cc = recvfrom(sock, rmsg, size, 0, sv_addr->ai_addr, &cadlen);

    if (cc<0) cc = JBXL_NET_RECV_ERROR;
    return cc;
}


/**
int  udp_send(int sock, char* smsg, int size, struct addrinfo* sv_addr)

sendto() をラッピングした関数．UDP経由でデータを送る．

データ(smsg)のサイズ sizeに0以下を指定した場合は，smsgは文字列で
あると見なしてサイズを自動的に計算する．

@param  sock    ソケット記述子
@param  smsg    送信するデータ
@param  size    送信するデータ（smsg）のサイズ．サイズが 0以下の場合は smsgは文字列であるとみなす．
@param  sv_addr サーバの情報を格納する addrinfo 構造体へのポインタ．

@retval 0以上  送信したバイト数．
@retval JBXL_NET_SEND_ERROR  失敗
@retval JBXL_ARGS_ERROR      不正な引数
*/
int  udp_send(int sock, char* smsg, int size, struct addrinfo* sv_addr)
{
    int cc;

    if (sv_addr==NULL) return JBXL_ARGS_ERROR;

    if (size<=0) size = (int)strlen(smsg);
    cc = sendto(sock, smsg, size, 0, sv_addr->ai_addr, (int)sv_addr->ai_addrlen);

    if (cc<0) cc = JBXL_NET_SEND_ERROR;
    return cc;
}


/**
int  tcp_recv(int sock, char* rmsg, int size)

recv()をラッピングした関数．TCP経由でデータを受信する．

@param  sock   ソケット記述子
@param  rmsg   受信用データバッファ．関数内で初期化される．
@param  size   データバッファのサイズ

@retval 1以上 受信したバイト数．
@retval 0     正常切断．
@retval JBXL_NET_RECV_ERROR  失敗
*/
int  tcp_recv(int sock, char* rmsg, int size)
{
    int cc;

    memset(rmsg, 0, size);
    cc = recv(sock, rmsg, size, 0);

    if (cc<0) cc = JBXL_NET_RECV_ERROR;
    return cc;
}


/**
int  tcp_send(int sock, char* smsg, int size)

send()をラッピングした関数．TCP経由でデータを送る．

データ(smsg)のサイズ sizeに0以下を指定した場合は，smsgは文字列であると見なして,サイズを自動的に計算する．

@param  sock   ソケット記述子
@param  smsg   送信するデータ
@param  size   送信するデータ（smsg）のサイズ．サイズが 0以下の場合は smsgは文字列であるとみなす．

@retval  0以上 送信したバイト数．
@retval  JBXL_NET_SEND_ERROR  失敗
*/
int  tcp_send(int sock, char* smsg, int size)
{
    int cc;

    if (size<=0) size = (int)strlen(smsg);
    cc = send(sock, smsg, size, 0);

    if (cc<0) cc = JBXL_NET_SEND_ERROR;
    return cc;
}


/**
int  udp_recv_wait(int sock, char* rmsg, int size, struct addrinfo* sv_addr, int tm)

UDP経由でデータを受信する．

タイムアウトの設定が可能．タイムアウトに 0を指定した場合, recv_wait()
関数を呼び出した時点で読み込み可能データがなければすぐにタイムアウトとなる (JBXL_NET_RECV_TIMEOUT が返る)．

@param  sock     ソケット記述子
@param  rmsg     受信用データバッファ．関数内で初期化される．
@param  size     データバッファのサイズ
@param  sv_addr  サーバの情報が格納された addrinfo 構造体へのポインタ．
@param  tm       タイムアウト時間．秒単位．

@retval  1以上   受信したバイト数．
@retval  0       正常切断．
@retval  JBXL_NET_RECV_ERROR     失敗．
@retval  JBXL_NET_RECV_TIMEOUT   タイムアウト．
*/
int  udp_recv_wait(int sock, char* rmsg, int size, struct addrinfo* sv_addr, int tm)
{
    int  cc;

    if (recv_wait(sock, tm)) {
        cc = udp_recv(sock, rmsg, size, sv_addr); 
    }
    else {
        return JBXL_NET_RECV_TIMEOUT;
    }

    if (cc<0) cc = JBXL_NET_RECV_ERROR;
    return cc;
}


/**
int  tcp_recv_wait(int sock, char* mesg, int sz, int tm)

TCP経由でデータを受信する．

タイムアウトの設定が可能．タイムアウトに 0を指定した場合, recv_wait()
関数を呼び出した時点で読み込み可能データがなければすぐにタイムアウトとなる (JBXL_NET_RECV_TIMEOUT が返る)．

@param  sock    ソケット記述子
@param  mesg    受信用データバッファ．関数内で初期化される．
@param  sz      データバッファのサイズ
@param  tm      タイムアウト時間．秒単位．

@retval  1以上  受信したバイト数．
@retval  0      おそらくは相手側がセッションをクローズした．
@retval  JBXL_NET_RECV_ERROR     受信エラー．
@retval  JBXL_NET_RECV_TIMEOUT   タイムアウト．
*/
int  tcp_recv_wait(int sock, char* mesg, int sz, int tm)
{
    int  cc;

    memset(mesg, 0, sz);
    if (recv_wait(sock, tm)) {
        cc = recv(sock, mesg, sz, 0); 
    }
    else {
        return JBXL_NET_RECV_TIMEOUT;
    }

    if (cc<0) cc = JBXL_NET_RECV_ERROR;
    return cc;
}


/**
int  tcp_send_mesgln(int sock, char* mesg)

TCPメッセージ(文字列)に改行(@\r@\n)を付け加えて送信する．

@param  sock   ソケット記述子
@param  mesg   送信用メッセージ

@retval 0以上  送信したバイト数．
@retval JBXL_NET_SEND_ERROR  失敗．
*/
int  tcp_send_mesgln(int sock, char* mesg)
{
    int   cc, sz;
    char* buf;

    sz = (int)strlen(mesg) + 3;    /* CR+LF+0x00 */
    buf = (char*)malloc(sz);
    if (buf==NULL) return JBXL_NET_SEND_ERROR;

    strncpy(buf, mesg, sz);
    memcpy(buf+sz-3, "\r\n", 3);
    cc = send(sock, buf, (int)strlen(buf), 0);

    free(buf);
    if (cc<0) cc = JBXL_NET_SEND_ERROR;
    return cc;
}


/**
int  tcp_recv_mstream(int sock, char* mesg, int sz, mstream* sb, int tm)

TCP経由でメッセージ(文字列)を受信する．受信メッセージはメッセージストリームバッファに一旦バッファリングされ，
この関数により一行ずつ読み出される．mesgには最大 sz-1文字が格納される．
もし，バッファ中の一行のデータが sz-1より大きい場合は，はみ出した部分は捨てられる．

mesgに格納される時，行中の改行コードは削除され，行末には必ず '@\0' が入る．
タイムアウトの設定が可能でタイムアウトに 0を指定した場合, 呼び出した時点で
読み込み可能データがなければすぐにタイムアウトとなる (JBXL_NET_RECV_TIMEOUT が返る)．

メッセージストリームのバッファ部が確保されていない場合は，最初に呼び出された時点で確保される．
一旦この関数を使用して，受信データをバッファリングしたら，ソケットをクローズするまで，
読み取りには必ず同じストリームを使用してこの関数を呼び出さばければならない．
そうで無い場合は受信データの整合性は保証されない．

@param  sock    ソケット記述子
@param  mesg    受信用データバッファ．予め十分なメモリ領域を確保しておく．
@param  sz      データバッファのサイズ
@param  sb      リングバッファ型のストリームバッファ． バッファ部が確保されていなければ，自動的に確保される．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上  mesgに格納したメッセージのバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_NET_RECV_ERROR     受信エラー．
@retval JBXL_ARGS_ERROR         引数に NULLのデータがある．
@retval JBXL_MALLOC_ERROR       メッセージバッファ部が無いので確保しようとしたが，確保に失敗した．
@retval JBXL_NET_BUF_ERROR      メッセージバッファにデータは存在するはずだが，原因不明の理由により獲得に失敗した．
@retval JBXL_NET_BUFSZ_ERROR    メッセージバッファ中のデータの長さが，mesgの長さより大きい．はみ出した部分は捨てられた．
@retval JBXL_NET_RECV_TIMEOUT   タイムアウト．
@retval JBXL_TOOLS_BUFSZ_ERROR  受信データをストリームバッファに格納できなかった（バッファの空きが足りない）．
*/
int  tcp_recv_mstream(int sock, char* mesg, int sz, mstream* sb, int tm)
{
    int  cc;
    unsigned char* pp;

    if (mesg==NULL || sb==NULL || sz<2) return JBXL_ARGS_ERROR;
    //memset(mesg, 0, sz);

    if (sb->buf==NULL) {
        *sb = make_mstream(RECVBUFSZ);
        if (sb->buf==NULL) return JBXL_MALLOC_ERROR;
    }

    while (sb->datano==0) {
        cc = tcp_recv_wait(sock, mesg, sz-1, tm);      // '\0' の分を残す
        if (cc<=0) {
            if (cc<0) cc = JBXL_NET_RECV_ERROR;
            return cc;
        }
        mesg[cc] = '\0';
        cc = put_mstream(sb, (unsigned char*)mesg);
        if (cc<0) return cc;        // ストリームに格納できなかった（データは格納されていない）
        //memset(mesg, 0, sz);
    }

    pp = get_mstream(sb);
    if (pp==NULL) return JBXL_NET_BUF_ERROR;
    int len = (int)strlen((const char*)pp);
    if (len>=sz) {
        memcpy(mesg, pp, sz-1);
        mesg[sz-1] = '\0';
        free(pp);
        return JBXL_NET_BUFSZ_ERROR;
    }
    memcpy(mesg, pp, len+1);                        // '\0' も含めてコピー

    free(pp);
    return (int)strlen(mesg);
}


#ifdef WIN32
    #define  JBXL_POLL(f, n, t)   WSAPoll((f), (ULONG)(n), (t))
    #define  JBXL_POLL_FD(s)      ((SOCKET)(s))
#else
    #define  JBXL_POLL(f, n, t)   poll((f), (nfds_t)(n), (t))
    #define  JBXL_POLL_FD(s)      (s)
#endif


/**
static long long  _monotonic_msec(void)

単調時計の現在値（ミリ秒）．時刻の変更（NTP や手動設定）の影響を受けない．取得できない場合は -1 を返す．
Windows では GetTickCount64()，それ以外では clock_gettime(CLOCK_MONOTONIC) を使う．
*/
static long long  _monotonic_msec(void)
{
#ifdef WIN32
    return (long long)GetTickCount64();
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)!=0) return -1;
    return (long long)ts.tv_sec*1000 + ts.tv_nsec/1000000;
#endif
}


/**
static int  _poll_sockets(struct pollfd* fds, int nfds, int tm)

poll() (Windows では WSAPoll()) で最大 tm秒待つ．select() と違い，ソケット番号が FD_SETSIZE 以上でも安全．
期限は最初に「現在（単調時計）+ tm秒」として決め，シグナルで中断された場合（EINTR）は，その期限までの残り時間で待ち直す．

@retval 1以上  イベントのあったソケットの数
@retval 0      タイムアウト
@retval -1     エラー
*/
static int  _poll_sockets(struct pollfd* fds, int nfds, int tm)
{
    if (tm<0) tm = 0;
    long long now = _monotonic_msec();
    if (now<0) return -1;
    const long long deadline = now + (long long)tm*1000;

    for (;;) {
        now = _monotonic_msec();
        if (now<0) return -1;
        long long msec = deadline - now;
        if (msec<0) msec = 0;
        if (msec>INT_MAX) msec = INT_MAX;

        int nd = JBXL_POLL(fds, nfds, (int)msec);
        if (nd>=0) return nd;
#ifndef WIN32
        if (errno==EINTR) {
            if (msec==0) return 0;                  // 期限切れ
            continue;                               // 期限までの残り時間で待ち直す
        }
#endif
        return -1;
    }
}


// 受信待ちで「読み込み可能」とみなすイベント．切断やエラーも recv() で検出できるので含める．POLLNVAL（無効なソケット）は含めない．
#define  JBXL_POLL_RECV_READY   (POLLIN | POLLHUP | POLLERR)
#define  JBXL_POLL_SEND_READY   (POLLOUT | POLLHUP | POLLERR)


/**
int   recv_wait(int sock, int tm)

簡易 受信 wait. ソケットにデータが受信されるまで待つ．スレッド対応

@param  sock  監視するソケット
@param  tm    タイムアウトの秒数

@retval TRUE  バッファにデータがある．
@retval FALSE タイムアウトした．
*/
int   recv_wait(int sock, int tm)
{
    struct pollfd fds[1];

    memset(fds, 0, sizeof(fds));
    fds[0].fd     = JBXL_POLL_FD(sock);
    fds[0].events = POLLIN;

    //DEBUG_MESG("Waiting sock = %d for %ds.\n", sock, tm);
    if (_poll_sockets(fds, 1, tm)<=0) return FALSE;
    return (fds[0].revents & JBXL_POLL_RECV_READY) ? TRUE : FALSE;
}


/**
int   recv_wait_twin(int sock1, int sock2, int tm)

簡易 受信 wait. 二つのソケット sock1, sock2 にデータが受信されるまで待つ．スレッド対応

@param  sock1 監視するソケット その1
@param  sock2 監視するソケット その2
@param  tm    タイムアウトの秒数

@retval 0     タイムアウトした．
@retval 1     sock1 のバッファにデータがある．
@retval 2     sock2 のバッファにデータがある．
@retval 3     sock1 と sock2 のバッファにデータがある．
*/
int   recv_wait_twin(int sock1, int sock2, int tm)
{
    int    ret = 0;
    struct pollfd fds[2];

    memset(fds, 0, sizeof(fds));
    fds[0].fd     = JBXL_POLL_FD(sock1);
    fds[0].events = POLLIN;
    fds[1].fd     = JBXL_POLL_FD(sock2);
    fds[1].events = POLLIN;

    if (_poll_sockets(fds, 2, tm)<=0) return 0;

    if (fds[0].revents & JBXL_POLL_RECV_READY) ret += 1;
    if (fds[1].revents & JBXL_POLL_RECV_READY) ret += 2;

    return ret;
}


/**
int   send_wait(int sock, int tm)

簡易 送信 wait. データが送信可能になるまで待つ．スレッド対応

@param  sock  監視するソケット
@param  tm    タイムアウトの秒数

@retval TRUE  バッファにデータがある．
@retval FALSE タイムアウトした．
*/
int   send_wait(int sock, int tm)
{
    struct pollfd fds[1];

    memset(fds, 0, sizeof(fds));
    fds[0].fd     = JBXL_POLL_FD(sock);
    fds[0].events = POLLOUT;

    //DEBUG_MESG("Waiting sock = %d for %ds.\n", sock, tm);
    if (_poll_sockets(fds, 1, tm)<=0) return FALSE;
    return (fds[0].revents & JBXL_POLL_SEND_READY) ? TRUE : FALSE;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// IP address
//

/**
struct sockaddr*  make_sockaddr_bynum(unsigned char* addr, int port, int family)

バイナリの IPv4/IPv6 アドレスとポート番号から 有効な struct sockaddr を作り出す

@param  addr    バイナリのIPアドレス（IPv4/IPv6） 
@param  port    ポート番号．0-65535
@param  family  プロトコルファミリー（AF_INET/AF_INET6)
@return sa      struct sockaddr へのポインタ．要 free．port が範囲外の場合は NULL
*/
struct sockaddr*  make_sockaddr_bynum(unsigned char* addr, int port, int family)
{
    if (addr==NULL) return NULL;
    if (port<0 || port>USHRT_MAX) return NULL;

    if (family==AF_INET6) {
        struct sockaddr_in6* sa = (struct sockaddr_in6*)calloc(1, sizeof(*sa));
        if (sa==NULL) return NULL;
        sa->sin6_family = AF_INET6;
        sa->sin6_port = htons((unsigned short)port);
        memcpy(&sa->sin6_addr, addr, sizeof(sa->sin6_addr));
        return (struct sockaddr*)sa;
    }

    struct sockaddr_in* sa = (struct sockaddr_in*)calloc(1, sizeof(*sa));
    if (sa==NULL) return NULL;
    sa->sin_family = AF_INET;
    sa->sin_port = htons((unsigned short)port);
    memcpy(&sa->sin_addr, addr, sizeof(sa->sin_addr));
    return (struct sockaddr*)sa;
}


/**
struct sockaddr*  make_sockaddr_bystr(const char* addr, int port)

文字列の IPv4/IPv6 アドレスとポート番号から 有効な struct sockaddr を作り出す

@param  addr    文字列のIPアドレス（IPv4/IPv6） 
@param  port    ポート番号．0-65535
@return sa      struct sockaddr へのポインタ．要 free．addr が数値のアドレスでない，または port が範囲外の場合は NULL
*/
struct sockaddr*  make_sockaddr_bystr(const char* addr, int port)
{
    int   err, family = -1;
    unsigned char num[16];
    struct sockaddr* sa;

    if (addr==NULL) return NULL;

    // IPv4射影アドレス (::ffff:192.0.2.1) は '.' も含むので，先に ':' を調べる
    if      (strchr(addr, ':')!=NULL) family = AF_INET6;
    else if (strchr(addr, '.')!=NULL) family = AF_INET;
    if (family<0) return NULL;

    memset(num, 0, 16);
    err = inet_pton(family, addr, num);
    if (err!=1) return NULL;

    sa  = make_sockaddr_bynum(num, port, family);
    return sa;
}


/**
char*  get_hostname_bynum(unsigned char* num, int family) 

IPv4/IPv6 アドレス（バイナリ）からホスト名を逆引きする． 

@param  num    IPv4/IPv6 アドレス（バイナリ） 
@param  family アドレスファミリー（AF_INET/AF_INET6） 
@return ホスト名（文字列）．要 free
*/
char*  get_hostname_bynum(unsigned char* num, int family) 
{
    int   len, err;
    char  htemp[LNAME];
    char* hname = NULL;
    struct sockaddr* sa;

    if (num==NULL) return NULL;
    if (family!=AF_INET6) family = AF_INET;

    sa = make_sockaddr_bynum(num, 0, family);
    if (sa==NULL) return NULL;

    if (family==AF_INET6) len = sizeof(struct sockaddr_in6);
    else                  len = sizeof(struct sockaddr_in);
    err = getnameinfo(sa, len, htemp, LNAME-1, NULL, 0, 0);
    if (err!=0) {
        free(sa);
        return NULL;
    }

    len = (int)strlen(htemp);
    hname = (char*)malloc(len+1);
    if (hname==NULL) {
        free(sa);
        return NULL;
    }

    free(sa);
    memcpy(hname, htemp, len+1);
    return hname;    
}


/**
char*  get_hostname_bystr(const char* addr) 

IPv4/IPv6 アドレス（文字列）からホスト名を逆引きする． 

@param  addr IPv4/IPv6 アドレス（文字列） 
@return ホスト名（文字列）．要 free
*/
char*  get_hostname_bystr(const char* addr) 
{
    int   len, err;
    char  htemp[LNAME];
    char* hname = NULL;
    struct sockaddr* sa;

    if (addr==NULL) return NULL;

    sa = make_sockaddr_bystr(addr, 0);
    if (sa==NULL) return NULL;

    if (sa->sa_family==AF_INET6) len = sizeof(struct sockaddr_in6);
    else                         len = sizeof(struct sockaddr_in);
    err = getnameinfo(sa, len, htemp, LNAME-1, NULL, 0, 0);
    if (err!=0) {
        free(sa);
        return NULL;
    }

    len = (int)strlen(htemp);
    hname = (char*)malloc(len+1);
    if (hname==NULL) {
        free(sa);
        return NULL;
    }

    free(sa);
    memcpy(hname, htemp, len+1);
    return hname;    
}


/**
char*  _get_hostname(const char* addr, int family)

IPv4/IPv6 アドレス（文字列）からホスト名を逆引きする．

FQDNを指定した場合は，正引きして逆引きするので，FQDNのチェックに使用できる．

@param  addr   IPアドレス（文字列）または FQDN
@param  family プロトコルファミリー（AF_INET/AF_INET6)

@return ホスト名（文字列）．要 free
*/
char*  _get_hostname(const char* addr, int family)
{
    int   len, err;
    char  htemp[LNAME];
    char* hname = NULL;

    struct addrinfo  hints;
    struct addrinfo* address;
    struct sockaddr* sa;
 
    if (addr==NULL) return NULL;
    if (family!=AF_INET && family!=AF_INET6 && family!=AF_UNSPEC) family = AF_UNSPEC;

    memset(&hints, 0, sizeof(struct addrinfo));
    hints.ai_family   = family;
    hints.ai_flags    = AI_PASSIVE;
    hints.ai_socktype = SOCK_DGRAM;  

    err = getaddrinfo(addr, 0, &hints, &address);
    if (err!=0 || address==NULL) return NULL;
    sa = (struct sockaddr*)address->ai_addr;

    if (sa->sa_family==AF_INET6) len = sizeof(struct sockaddr_in6);
    else                         len = sizeof(struct sockaddr_in);
    err = getnameinfo(sa, len, htemp, LNAME-1, NULL, 0, 0);
    if (err!=0) {
        freeaddrinfo(address);
        return NULL;
    }

    len = (int)strlen(htemp);
    hname = (char*)malloc(len+1);
    if (hname==NULL) {
        freeaddrinfo(address);
        return NULL;
    }

    freeaddrinfo(address);
    memcpy(hname, htemp, len+1);
    return hname;    
}


/**
char*  get_ipaddr_byname(const char* hostname, int family)

ホスト名から IPv4/IPv6 アドレス（文字列）を獲得する．

@param  hostname ホスト名
@param  family IPのアドレスファミリー AF_INET/AF_INET6
@return IPv4/IPv6 アドレス（文字列）へのポインタ．要 free
*/
char*  get_ipaddr_byname(const char* hostname, int family)
{
    int   len;
    char* ip;
    unsigned char* ipnum;

    if (family!=AF_INET6) family = AF_INET;

    ipnum = get_ipaddr_byname_num(hostname, family);   // 4Byte or 16Byte
    if (ipnum==NULL) return NULL;

    if (family==AF_INET6) len = LEN_IPADDR6;
    else                  len = LEN_IPADDR;
    ip = (char*)malloc(len);
    if (ip==NULL) {
        free(ipnum);
        return NULL;
    }
    memset(ip, 0, len);
        
    inet_ntop(family, ipnum, ip, len);
    free(ipnum);
    return ip;
}


/**
unsigned char*  get_ipaddr_byname_num(const char* hostname, int family)

ホスト名から IPv4/IPv6 アドレス（バイナリ）を獲得する．

@param  hostname ホスト名
@param  family IPのアドレスファミリー AF_INET/AF_INET6
@return IPv4/IPv6 アドレス（バイナリ）へのポインタ（長さ 4/16Byte）．要 free
*/
unsigned char*  get_ipaddr_byname_num(const char* hostname, int family)
{
    return _get_ipaddr_num(hostname, family, 0);
}


/**
static unsigned char*  _get_ipaddr_num(const char* hostname, int family, int flags)

get_ipaddr_byname_num() の本体．

@param  hostname ホスト名
@param  family   IPのアドレスファミリー AF_INET/AF_INET6
@param  flags    getaddrinfo() の ai_flags．AI_NUMERICHOST なら数値のアドレスだけを受け付け，名前解決をしない．
@return IPv4/IPv6 アドレス（バイナリ）へのポインタ（長さ 4/16Byte）．要 free
*/
static unsigned char*  _get_ipaddr_num(const char* hostname, int family, int flags)
{
    if (hostname==NULL) return NULL;
    if (family!=AF_INET6) family = AF_INET;

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_flags = flags;
    struct addrinfo* address;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = family;
    if (getaddrinfo(hostname, NULL, &hints, &address)!=0 || address==NULL) return NULL;

    const void* binary;
    size_t size;
    if (family==AF_INET6) {
        const struct sockaddr_in6* sa = (const struct sockaddr_in6*)address->ai_addr;
        binary = &sa->sin6_addr;
        size = sizeof(sa->sin6_addr);
    }
    else {
        const struct sockaddr_in* sa = (const struct sockaddr_in*)address->ai_addr;
        binary = &sa->sin_addr;
        size = sizeof(sa->sin_addr);
    }
    unsigned char* result = (unsigned char*)malloc(size);
    if (result!=NULL) memcpy(result, binary, size);
    freeaddrinfo(address);
    return result;
}


#ifdef WIN32

#include <iphlpapi.h>
#pragma comment( lib, "iphlpapi.lib" )

/**
char* get_myipaddr(int family)

自分の IPv4/IPv6 アドレスとネットマスクを [IPアドレス]/[ネットマスク] の形式の文字列で返す．@n
例：192.168.1.10/255.255.255.0，2001:db8::1/ffff:ffff:ffff:ffff::

ループバック，リンクローカル (169.254.0.0/16，fe80::/10)，未指定アドレスは対象としない．@n
稼働していないインターフェイスのアドレス，有効期間が切れたアドレス，使用できない状態のアドレス（重複検出中，重複等）も対象としない．@n
該当するアドレスが複数ある場合は，OS が返す順番で最初のものを返す．

@attention 対象とするアドレスの条件は WIN32 の場合である．Linux の場合は，インターフェイスの稼働状態，アドレスの有効期間と状態は調べない．
また，除外するループバックは 127.0.0.1 と ::1 で始まるもの，IPv6 のリンクローカルは fe80: で始まるものだけである．

@param  family  プロトコルファミリー（AF_INET/AF_INET6)

@return [IPアドレス]/[ネットマスク]（文字列）へのポインタ．要 free
@retval NULL  該当するアドレスが無い．または取得に失敗した．
*/
char* get_myipaddr(int family)
{
    int   i, len, alen, salen, prefix, fndflg;
    char* ipa;
    char  address[LNAME];
    unsigned char ip[16], mask[16];
    IP_ADAPTER_ADDRESSES* pp, * pl;
    IP_ADAPTER_UNICAST_ADDRESS* pu;

    if (family != AF_INET6) family = AF_INET;
    alen  = (family == AF_INET6) ? 16 : 4;
    salen = (family == AF_INET6) ? (int)sizeof(struct sockaddr_in6) : (int)sizeof(struct sockaddr_in);

    // 必要なサイズは呼び出しの間に変わることがあるので，回数を限って繰り返す
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG err = ERROR_BUFFER_OVERFLOW, size = 0;

    pp = NULL;
    for (i = 0; i < 5 && err == ERROR_BUFFER_OVERFLOW; i++) {
        if (size > 0) {
            free(pp);
            pp = (IP_ADAPTER_ADDRESSES*)malloc(size);
            if (pp == NULL) return NULL;
            memset(pp, 0, size);
        }
        err = GetAdaptersAddresses(family, flags, NULL, pp, &size);
    }
    if (err != ERROR_SUCCESS) {
        free(pp);
        return NULL;
    }

    prefix = 0;
    fndflg = OFF;
    for (pl = pp; pl != NULL && fndflg == OFF; pl = pl->Next) {
        if (pl->OperStatus != IfOperStatusUp) continue;         // 稼働していないインターフェイス
        for (pu = pl->FirstUnicastAddress; pu != NULL; pu = pu->Next) {
            struct sockaddr* sa = pu->Address.lpSockaddr;
            if (sa == NULL || pu->Address.iSockaddrLength < salen) continue;    // 長さを確認してから中身を見る
            if (sa->sa_family != family) continue;
            if (pu->ValidLifetime == 0) continue;               // 0xffffffff は無期限
            if (pu->DadState != IpDadStatePreferred && pu->DadState != IpDadStateDeprecated) continue;
            if ((int)pu->OnLinkPrefixLength > alen*8) continue; // 不正なプレフィックス長 (不明の場合は 255)

            if (family == AF_INET6) {
                struct in6_addr* a6 = &((struct sockaddr_in6*)sa)->sin6_addr;
                if (IN6_IS_ADDR_LINKLOCAL(a6) || IN6_IS_ADDR_LOOPBACK(a6) || IN6_IS_ADDR_UNSPECIFIED(a6)) continue;
                memcpy(ip, a6, alen);
            }
            else {
                unsigned char* ch = (unsigned char*)&((struct sockaddr_in*)sa)->sin_addr;
                if ((ch[0] == 169 && ch[1] == 254) || ch[0] == 127) continue;
                if (ch[0] == 0 && ch[1] == 0 && ch[2] == 0 && ch[3] == 0) continue;
                memcpy(ip, ch, alen);
            }
            prefix = (int)pu->OnLinkPrefixLength;
            fndflg = ON;
            break;
        }
    }
    free(pp);
    if (fndflg == OFF) return NULL;         // 該当するアドレスが無い

    _prefix_to_netmask(prefix, mask, alen);

    // [IPアドレス]/[ネットマスク]．IPv6 でも最大 45 + 1 + 45 + 1 バイトなので address に収まる
    memset(address, 0, LNAME);
    if (inet_ntop(family, ip, address, LNAME) == NULL) return NULL;
    len = (int)strlen(address);
    address[len++] = '/';
    if (inet_ntop(family, mask, address + len, LNAME - len) == NULL) return NULL;

    len = (int)strlen(address) + 1;
    ipa = (char*)malloc(len);
    if (ipa == NULL) return NULL;
    memcpy(ipa, address, len);

    return ipa;
}

#else

#include <ifaddrs.h>


/**
static int  _is_usable_ifaddr(struct ifaddrs* ifap, int family)

自分の IPアドレスとして使えるかどうかを調べる．条件は Windows の get_myipaddr() に合わせる．
稼働していないインターフェイス，ループバック，リンクローカル，未指定アドレスは使わない．IPv4 のマルチキャストも使わない．
*/
static int  _is_usable_ifaddr(struct ifaddrs* ifap, int family)
{
    if (ifap->ifa_addr==NULL || ifap->ifa_addr->sa_family!=family) return FALSE;
    if (!(ifap->ifa_flags & IFF_UP) || !(ifap->ifa_flags & IFF_RUNNING)) return FALSE;

    if (family==AF_INET6) {
        struct in6_addr* a6 = &((struct sockaddr_in6*)ifap->ifa_addr)->sin6_addr;
        if (IN6_IS_ADDR_LINKLOCAL(a6) || IN6_IS_ADDR_LOOPBACK(a6) || IN6_IS_ADDR_UNSPECIFIED(a6)) return FALSE;
    }
    else {
        unsigned char* ch = (unsigned char*)&((struct sockaddr_in*)ifap->ifa_addr)->sin_addr;
        if ((ch[0]==169 && ch[1]==254) || ch[0]==127) return FALSE;
        if (ch[0]==0 && ch[1]==0 && ch[2]==0 && ch[3]==0) return FALSE;
        if ((ch[0] & 0xf0)==0xe0) return FALSE;         // multi cast
    }
    return TRUE;
}


char*  get_myipaddr(int family) 
{
    int    err, flg, len, lst;
    struct ifaddrs *if_addr;
    struct ifaddrs *ifap;

    char  htemp[LNAME];
    char* haddr = NULL;

    if (family!=AF_INET6) {
        family = AF_INET;
         len = sizeof(struct sockaddr_in);
    }
    else {
         len = sizeof(struct sockaddr_in6);
    }
    //
    err = getifaddrs(&if_addr);
    if (err<0) return NULL;

    flg  = OFF;
    ifap = if_addr;
    while(ifap!=NULL) {
        if (_is_usable_ifaddr(ifap, family)) {
            memset(htemp, 0, LNAME);
            err = getnameinfo(ifap->ifa_addr, len, htemp, LNAME, NULL, 0, NI_NUMERICHOST);
            if (err==0) {
                flg = ON;
                break;
            }
        }
        ifap=ifap->ifa_next;
    }
    if (flg==OFF) {
        freeifaddrs(if_addr);
        return NULL;
    }

    lst = strlen(htemp);
    if (LNAME-lst-1<=0 || ifap->ifa_netmask==NULL) {
        freeifaddrs(if_addr);
        return NULL;
    }
    htemp[lst++] = '/';

    // ifap は if_addr の一部なので，解放する前にネットマスクを取得する
    err = getnameinfo(ifap->ifa_netmask, len, &(htemp[lst]), LNAME-lst, NULL, 0, NI_NUMERICHOST);
    freeifaddrs(if_addr);
    if (err!=0) return NULL;

    len = strlen(htemp) + 1;
    haddr = (char*)malloc(len);
    if (haddr==NULL) return NULL;
    memset(haddr, 0, len);
    memcpy(haddr, htemp, len-1);

    return haddr;    
}

#endif


/**
自分の IPアドレスとネットマスクをバイナリで返す．

@param  family  AF_INET または AF_INET6．AF_INET6 以外は AF_INET とみなす
@return アドレスとネットマスクを続けて格納した領域（IPv4 は 4+4 バイト，IPv6 は 16+16 バイト）．要 free()．失敗した場合は NULL
*/
unsigned char*  get_myipaddr_num(int family) 
{
    int   len, err;
    char* pos;
    char* htemp;
    unsigned char* haddr = NULL;

    if (family!=AF_INET6) family = AF_INET;

    //
    htemp = get_myipaddr(family);
    if (htemp==NULL) return NULL;

    pos = strstr(htemp, "/");
    if (pos==NULL) {
        free(htemp);
        return NULL;
    }
    *pos = '\0';

    if (family==AF_INET6) len = 16;
    else                  len = 4;
    haddr = (unsigned char*)malloc(len*2);
    if (haddr==NULL) {
        free(htemp);
        return NULL;
    }
    memset(haddr, 0, len*2);

    err = inet_pton(family, htemp, haddr);
    if (err!=1) {
        free(haddr);
        free(htemp);
        return NULL;
    }

    err = inet_pton(family, pos+1, haddr+len);
    free(htemp);
    if (err!=1) {
        free(haddr);
        return NULL;
    }

    return haddr;    
}


/**
char*  _get_localip_bydest(const char* dest, int family)

接続先を指定して，そこへ接続する インターフェイスのIPアドレスを得る．自分自身の IPアドレスを得るもう一つの方法．

@param  dest   接続先の IPv4/IPv6 アドレス または FQDN
@param  family プロトコルファミリー（AF_INET/AF_INET6)

@return IPv4/IPv6 アドレス(文字列)へのポインタ．要 free
*/
char*  _get_localip_bydest(const char* dest, int family)
{
    if (family!=AF_INET && family!=AF_INET6) family = AF_UNSPEC;

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    struct addrinfo* remote;
    hints.ai_family = family;
    hints.ai_flags = AI_PASSIVE;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(dest, "9999", &hints, &remote)!=0 || remote==NULL) return NULL;

    // 経路の無い候補は connect() に失敗するので，次の候補を試す．UDP なので相手には何も送らない
    struct sockaddr_storage local;
    int named = -1;
    struct addrinfo* ap;
    for (ap=remote; ap!=NULL && named!=0; ap=ap->ai_next) {
        int sock = _open_socket(ap->ai_family, ap->ai_socktype, ap->ai_protocol);
        if (sock<0) continue;
        socklen_t length = sizeof(local);
        if (connect(sock, ap->ai_addr, (int)ap->ai_addrlen)==0) named = getsockname(sock, (struct sockaddr*)&local, &length);
        socket_close(sock);
    }
    freeaddrinfo(remote);
    if (named!=0) return NULL;

    const void* binary;
    size_t size;
    if (local.ss_family==AF_INET6) {
        binary = &((struct sockaddr_in6*)&local)->sin6_addr;
        size = LEN_IPADDR6;
    }
    else {
        binary = &((struct sockaddr_in*)&local)->sin_addr;
        size = LEN_IPADDR;
    }
    char* result = (char*)malloc(size);
    if (result!=NULL && inet_ntop(local.ss_family, binary, result, size)==NULL) {
        free(result);
        return NULL;
    }
    return result;
}


/**
char*  get_mynetaddr(int family)

自分のネットワークアドレスを返す

@param  family プロトコルファミリー（AF_INET/AF_INET6)

@return ネットワークアドレス(文字列)へのポインタ．要 free
*/
char*  get_mynetaddr(int family)
{
    int  len;
    char* net;
    unsigned char* pp;

    len = LEN_IPADDR6;
    if (family!=AF_INET6) {
        len = LEN_IPADDR;
        family = AF_INET;
    }

    pp = get_mynetaddr_num(family);
    if (pp==NULL) return NULL;

    net = (char*)malloc(len);
    if (net==NULL) {
        free(pp);
        return NULL;
    }
    memset(net, 0, len);

    inet_ntop(family, pp, net, len);
    free(pp);
    return net;
}


/**
unsigned char*  get_mynetaddr_num(int family)

自分のネットワークアドレスを返す

@param  family  AF_INET または AF_INET6
@return ネットワークアドレス(バイナリ)へのポインタ（長さは IPv4 が 4byte，IPv6 が 16byte）．要 free．失敗した場合は NULL
*/
unsigned char*  get_mynetaddr_num(int family)
{
    int  i, len;
    unsigned char* net;
    unsigned char* ip;
    unsigned char* mk;
        
    len = 16;
    if (family!=AF_INET6) len = 4;

    ip = get_myipaddr_num(family);
    if (ip==NULL) return NULL;
    mk = &(ip[len]);

    net = (unsigned char*)malloc(len);
    if (net==NULL) {
        free(ip);
        return NULL;
    }
    for (i=0; i<len; i++) net[i] = ip[i] & mk[i];

    free(ip);
    return net;
}



//////////////////////////////////////////////////////////////////////////////////
// Tools
//

/**
int  is_same_sockaddr(struct sockaddr* addr1, struct sockaddr* addr2) 

addr1 と addr2が格納する IPアドレスとポート番号が同じかどうか検査する．@n
IPv6 のリンクローカルアドレス (fe80::/10) とリンクローカル以下のマルチキャストアドレス (ff01::/16，ff02::/16 等) の場合は，
スコープID も検査する．0 は「任意のゾーン」ではなく，0 と 0以外は異なるものとみなす．

@param  addr1  比較する sockaddr 構造体へのポインタ
@param  addr2  比較する sockaddr 構造体へのポインタ

@retval TRUE   同じホスト
@retval FALSE  違うホスト
*/
int  is_same_sockaddr(struct sockaddr* addr1, struct sockaddr* addr2) 
{
    int  i, len;
    unsigned char       *p1,   *p2;
    struct sockaddr_in  *sa1,  *sa2;
    struct sockaddr_in6 *sa61, *sa62;

    if (addr1==NULL || addr2==NULL) return FALSE;
    if (addr1->sa_family!=addr2->sa_family) return FALSE;

    if (addr1->sa_family==AF_INET) {
        sa1 = (struct sockaddr_in*)addr1;
        sa2 = (struct sockaddr_in*)addr2;

        p1  = (unsigned char*)&(sa1->sin_addr);
        p2  = (unsigned char*)&(sa2->sin_addr);
        len = sizeof(sa1->sin_addr);
        for (i=0; i<len; i++) {
            if (p1[i]!=p2[i]) return FALSE;
        }

        p1  = (unsigned char*)&(sa1->sin_port);
        p2  = (unsigned char*)&(sa2->sin_port);
        len = sizeof(sa1->sin_port);
        for (i=0; i<len; i++) {
            if (p1[i]!=p2[i]) return FALSE;
        }
    }
    else {
        sa61 = (struct sockaddr_in6*)addr1;
        sa62 = (struct sockaddr_in6*)addr2;

        p1  = (unsigned char*)&(sa61->sin6_addr);
        p2  = (unsigned char*)&(sa62->sin6_addr);
        len = sizeof(sa61->sin6_addr);
        for (i=0; i<len; i++) {
            if (p1[i]!=p2[i]) return FALSE;
        }

        // スコープIDに意味があるアドレス
        if ((p1[0]==0xfe && (p1[1]&0xc0)==0x80) || (p1[0]==0xff && ((p1[1]&0x0f)==0x01 || (p1[1]&0x0f)==0x02))) {
            if (sa61->sin6_scope_id!=sa62->sin6_scope_id) return FALSE;
        }

        p1  = (unsigned char*)&(sa61->sin6_port);
        p2  = (unsigned char*)&(sa62->sin6_port);
        len = sizeof(sa61->sin6_port);
        for (i=0; i<len; i++) {
            if (p1[i]!=p2[i]) return FALSE;
        }
    }

    return TRUE;
}


/**
int  is_same_network(char* addr1, char* addr2, char* mask)

文字型アドレス addr1 と addr2が同じネットワークに属しているかどうかチェックする．@n
addr1, addr2, mask は全て同じアドレスファミリーの数値のアドレスでなければならない．名前解決はしない．

@param  addr1  比較するアドレス（文字型）．FQDN は不可
@param  addr2  比較するアドレス（文字型）．FQDN は不可
@param  mask   ネットマスク（文字型）

@retval TRUE   同じネットワークである．
@retval FALSE  同じネットワークでない．
*/
int  is_same_network(char* addr1, char* addr2, char* mask)
{
    int  ret, family;
    unsigned char* a1;
    unsigned char* a2;
    unsigned char* mk;

    if (addr1==NULL || addr2==NULL || mask==NULL) return FALSE;

    a1 = (unsigned char*)strstr(addr1, ":");
    a2 = (unsigned char*)strstr(addr2, ":");
    mk = (unsigned char*)strstr(mask,  ":");
    if      (a1!=NULL && a2!=NULL && mk!=NULL)  family = AF_INET6;
    else if (a1==NULL && a2==NULL && mk==NULL)  family = AF_INET;
    else return FALSE;

    a1 = to_address_num(addr1, 0, 0, family);
    a2 = to_address_num(addr2, 0, 0, family);
    mk = to_address_num(mask,  0, 0, family);
    if (a1==NULL || a2==NULL || mk==NULL) {
        freeNull(a1);
        freeNull(a2);
        freeNull(mk);
        return FALSE;
    }

    ret = is_same_network_num(a1, a2, mk, family);
    freeNull(a1);
    freeNull(a2);
    freeNull(mk);
    
    return ret;
}


/**
int  is_same_network_num(unsigned char* addr1, unsigned char* addr2, unsigned char* mask, int family)

数字型アドレス addr1 と addr2が同じネットワークに属しているかどうかチェックする．

@param  addr1  比較するアドレス（数字型）4/16Byte
@param  addr2  比較するアドレス（数字型）4/16Byte
@param  mask   ネットマスク（数字型）4/16Byte
@param  family アドレスファミリー (AF_INET/AF_INET6)

@retval TRUE   同じネットワークである．
@retval FALSE  同じネットワークでない
*/
int  is_same_network_num(unsigned char* addr1, unsigned char* addr2, unsigned char* mask, int family)
{
    int i, len;

    if (addr1==NULL || addr2==NULL) return FALSE;

    len = 16;
    if (family!=AF_INET6) len = 4;

    if (mask==NULL) {
        for (i=0; i<len; i++) {
            if (addr1[i] != addr2[i]) return FALSE;
        }
    }
    else {
        for (i=0; i<len; i++) {
            if ((addr1[i] & mask[i]) != (addr2[i] & mask[i])) return FALSE;
        }
    }
    return TRUE;
}


/**
static void  _prefix_to_netmask(int prefix, unsigned char* mask, int len)

プレフィックス長からバイナリのネットマスクを作る．

@param      prefix  プレフィックス長．0 - len*8
@param[out] mask    ネットマスクを格納するバッファ．len Byte
@param      len     ネットマスクの長さ．4/16Byte
*/
static void  _prefix_to_netmask(int prefix, unsigned char* mask, int len)
{
    int i, bits;

    for (i=0; i<len; i++) {
        bits = prefix - i*8;
        if      (bits>=8) mask[i] = 0xff;
        else if (bits<=0) mask[i] = 0;
        else              mask[i] = (unsigned char)((0xff<<(8-bits)) & 0xff);
    }
}


/**
static int  _parse_netmask(const char* str, unsigned char* mask, int family)

ネットマスク（文字列）をバイナリに変換する．to_address_num() の下請け．
空白，又は ',' 以降は無視する（アドレスのリストのコメント等）．

次の形式を受け付ける．それ以外は失敗とする．
<ul>
<li>数字だけ：プレフィックス長（IPv4: 0-32，IPv6: 0-128）．@n
  IPv4 の場合は，最初のオクテットだけのネットマスクも受け付ける（128，192，224，240，248，252，254，255）．例：255 → 255.0.0.0</li>
<li>IPv4：'.' 区切りの 1-4個のオクテット．省略された場所は 0とみなす．例：255.255 → 255.255.0.0</li>
<li>IPv6：IPv6 アドレスの表記．後ろを省略した場合は 0とみなす．例：ffff:ffff → ffff:ffff::</li>
</ul>

'.' や ':' で書かれたネットマスクのビットが連続しているかどうかはチェックしない．

@param      str     ネットマスク（文字列）
@param[out] mask    ネットマスクを格納するバッファ．4/16Byte
@param      family  アドレスファミリー (AF_INET/AF_INET6)

@retval TRUE   成功
@retval FALSE  形式が正しくない．
*/
static int  _parse_netmask(const char* str, unsigned char* mask, int family)
{
    char buf[LNAME];
    int  i, n, len, val, digit;

    // 空白，',' の前まで
    len = 0;
    while (len<LNAME && str[len]!='\0' && str[len]!=',' && !isspace((unsigned char)str[len])) len++;
    if (len==0 || len>LNAME-3) return FALSE;        // 後で "::" を付けることがある
    memcpy(buf, str, len);
    buf[len] = '\0';

    digit = TRUE;
    for (i=0; i<len; i++) {
        if (buf[i]<'0' || buf[i]>'9') digit = FALSE;
    }

    // 数字だけ
    if (digit) {
        val = 0;
        for (i=0; i<len; i++) {
            val = val*10 + (buf[i]-'0');
            if (val>255) return FALSE;
        }
        if (family==AF_INET6) {
            if (val>128) return FALSE;
            _prefix_to_netmask(val, mask, 16);
            return TRUE;
        }
        if (val<=32) {
            _prefix_to_netmask(val, mask, 4);
            return TRUE;
        }
        if ((((~val & 0xff) + 1) & (~val & 0xff))!=0) return FALSE;     // 上位ビットから連続していない
        memset(mask, 0, 4);
        mask[0] = (unsigned char)val;
        return TRUE;
    }

    if (family==AF_INET6) {
        if (inet_pton(AF_INET6, buf, mask)==1) return TRUE;
        // 後ろが省略された場合
        if (strstr(buf, "::")!=NULL) return FALSE;
        if (buf[len-1]==':') memcpy(buf+len, ":",  2);
        else                 memcpy(buf+len, "::", 3);
        if (inet_pton(AF_INET6, buf, mask)==1) return TRUE;
        return FALSE;
    }

    // IPv4
    memset(mask, 0, 4);
    i = 0;
    for (n=0; n<4 && i<len; n++) {
        val = 0;
        digit = 0;                          // 桁数
        while (buf[i]>='0' && buf[i]<='9') {
            val = val*10 + (buf[i]-'0');
            if (val>255) return FALSE;
            i++;
            digit++;
        }
        if (digit==0) return FALSE;
        mask[n] = (unsigned char)val;
        if (buf[i]=='.') i++;
        else if (buf[i]!='\0') return FALSE;
    }
    if (i<len) return FALSE;                // オクテットが多い
    if (n==4 && buf[len-1]=='.') return FALSE;
    return TRUE;
}


/**
unsigned char*  to_address_num(char* addr, int mode, int mask, int family)

文字型のアドレス [IPアドレス]/[ネットマスク] (例：202.26.159.140/255.255.255.0）を
数字型のアドレス（unsigned char* num）8/32Byte へ変換する．

ネットマスク部の省略された場所は 0とみなされる（例：202.26.0.0/255 → 202.26.0.0/255.0.0.0） @n
ネットマスク部全体が省略された場合は IPアドレス部に依存する．(202.26.0.0 → 202.26.0.0/255.255.0.0) @n
CIDER形式（プレフィックス長．IPv4: 0-32，IPv6: 0-128）にも対応．@n
ネットマスク部の形式が正しくない場合（範囲外のプレフィックス長，数値以外，'/' が複数ある等）は NULL を返す．@n
ただし '.' や ':' で書かれたネットマスクのビットが連続しているかどうかはチェックしない．

@param  addr   変換する文字型のIPアドレス または FQDN．変更しない．
@param  mode   @b 0:     数値のIPアドレス以外は NULL を返す．名前解決はしない．
@n             @b 0以外: FQDNはIPアドレスに変換して返す（時間がかかる）
@param  mask   @b 0:     サブネットマスクの処理をしない．
@n             @b 0以外: サブネットマスクの処理を行う．
@param  family アドレスファミリー (AF_INET/AF_INET6)

@return [IPv4/IPv6 アドレス],[ネットマスク] の長さ8/32Byteのバイナリ．要 free．mask が 0 の場合もネットマスク部（全て 0）を含む．
@retval NULL  変換できない．またはメモリ不足．
*/
unsigned char*  to_address_num(char* addr, int mode, int mask, int family)
{
    unsigned char* num;
    unsigned char* uc;
    char* ps;
    char* mk;
    int   i, len, ok;

    if (addr==NULL) return NULL;

    len = 16;
    if (family!=AF_INET6) {
        len  = 4;
        family = AF_INET;
    }

    // IPアドレス部の変換
    ps = awk(addr, '/', 1);
    if (ps==NULL) return NULL;
    if (ps[0]=='\0') {
        free(ps);
        return NULL;
    }

    // mode==0 の場合と，':' を含む（ホスト名ではあり得ない）場合は，数値のアドレスとしてだけ解析し，名前解決はしない
    if (mode==0 || strchr(ps, ':')!=NULL) uc = _get_ipaddr_num(ps, family, AI_NUMERICHOST);
    else                                  uc = _get_ipaddr_num(ps, family, 0);
    free(ps);
    if (uc==NULL) return NULL;

    num = (unsigned char*)malloc(len*2);
    if (num==NULL) {
        free(uc);
        return NULL;
    }
    memset(num, 0, len*2);
    memcpy(num, uc, len);
    free(uc);

    if (mask==0) return num;

    // 以下，サブネットマスク処理
    mk = strchr(addr, '/');

    // サブネットマスク部が省略された場合の処理 
    if (mk==NULL || mk[1]=='\0') {
        int f = OFF;
        for (i=len-1; i>=0; i--) {
            if (num[i]!=0 || f==ON) {
                num[i+len] = 0xff;
                f = ON;
            }
            else {
                num[i+len] = 0;
            }
        }
        return num;
    }

    // サブネットマスク部の処理
    ok = _parse_netmask(mk+1, num+len, family);
    if (!ok) {
        free(num);
        return NULL;
    }

    return num;
}


/**
char*  to_address_char(unsigned char* addr, int mask, int family)

数字型の IPv4/IPv6 アドレス（サブネット付き）8/32Byteを文字型の [IPアドレス]/[ネットマスク] に変換する．

addr は必ずネットマスクの情報を含み，長さが 8/32Byteでないといけない．@n
to_address_num()と対で使うのが安全．

@param  addr   変換するバイバリ型のIPアドレス
@param  mask   @b 0:     サブネットマスクの処理をしない．
@n             @b 0以外: サブネットマスクの処理を行う．
@param  family アドレスファミリー (AF_INET/AF_INET6)

@return [IPv4/IPv6 アドレス]/[ネットマスク] 形式の文字列．要 free

@see to_address_num()
*/
char*  to_address_char(unsigned char* addr, int mask, int family)
{
    int mlen, plen, slen;
    char* str;
    if (addr==NULL) return NULL;

    plen = 16;
    mlen = LEN_IPADDR6*2;
    if (family!=AF_INET6) {
        family = AF_INET;
        plen = 4;
        mlen = LEN_IPADDR*2;
    }

    str = (char*)malloc(mlen);
    if (str==NULL) return NULL;
    memset(str, 0, mlen);

    inet_ntop(family, addr, str, mlen);
    if (mask==0) return str;

    slen = (int)strlen(str);
    str[slen++] = '/';
    inet_ntop(family, addr+plen, str+slen, mlen-slen);

    return str;
}


/**
void  udp_hole_punching(int sock, struct sockaddr_in addr, int nm)

sock を使って，addrへ nmバイトの NULLデータを送信する．

@param  sock ソケット記述子
@param  addr 相手のホストの情報が格納されて sockaddr_in 構造体
@param  nm   送信するデータ(NULL)の長さ
*/
void  udp_hole_punching(int sock, struct addrinfo* addr, int nm)
{
    char data[LBUF];

    if (nm<=0) nm = 4;                // for SLVoice
    else if (nm>LBUF) nm = LBUF;

    memset(data, 0, nm);
    udp_send(sock, data, nm, addr);

    return;
}



//////////////////////////////////////////////////////////////////////////////////
// for IPv4 only
//

/**
UDP (IPv4) のソケットを作り，送信先のアドレスを sv_addr に設定する．

@param      hostname  送信先のホスト名または IPアドレス
@param      port      送信先のポート番号
@param[out] sv_addr   送信先のアドレスの格納先．NULL は不可
@return ソケット記述子
@retval JBXL_NET_INFO_ERROR    引数が不正，またはホストの情報を得られない
@retval JBXL_NET_SOCKET_ERROR  ソケットを作れない
*/
int  udp_client_socket_sockaddr_in(char* hostname, int port, struct sockaddr_in* sv_addr)
{
    int  sofd;
    struct hostent* shost = NULL; 
 
    if (sv_addr==NULL) return JBXL_NET_INFO_ERROR;
    if (port<0 || port>USHRT_MAX) return JBXL_NET_INFO_ERROR;

    sofd = _open_socket(AF_INET, SOCK_DGRAM, 0);
    if (sofd<0) return JBXL_NET_SOCKET_ERROR;

    shost = gethostbyname(hostname); 
    if (shost==NULL) {
        socket_close(sofd);
        return JBXL_NET_INFO_ERROR;
    }

    memset(sv_addr, 0, sizeof(*sv_addr));
    sv_addr->sin_family = AF_INET;
    sv_addr->sin_port   = htons((unsigned short)port);
    memcpy(&(sv_addr->sin_addr), shost->h_addr, shost->h_length);
   
    return sofd;
}


/**
UDP (IPv4) のデータを受信する．

@param      sock     ソケット記述子
@param[out] rmsg     受信データの格納先．受信の前に 0 で埋める
@param      size     rmsg の大きさ（バイト）
@param[out] sv_addr  送信元のアドレスの格納先
@return 受信した長さ（バイト）．sv_addr が NULL の場合は 0，失敗した場合は負の値
*/
int  udp_recv_sockaddr_in(int sock, char* rmsg, int size, struct sockaddr_in* sv_addr)
{
    int cc;
    socklen_t cadlen;

    if (sv_addr==NULL) return 0;

    cadlen = sizeof(*sv_addr);
    memset(rmsg, 0, size);
    cc = recvfrom(sock, rmsg, size, 0, (struct sockaddr*)sv_addr, &cadlen);

    return cc;
}


/**
UDP (IPv4) のデータを送信する．

@param  sock     ソケット記述子
@param  smsg     送信するデータ
@param  size     送信する長さ（バイト）．0以下の場合は smsg を文字列とみなして長さを求める
@param  sv_addr  送信先のアドレス
@return 送信した長さ（バイト）．sv_addr が NULL の場合は 0，失敗した場合は負の値
*/
int  udp_send_sockaddr_in(int sock, char* smsg, int size, struct sockaddr_in* sv_addr)
{
    int cc;

    if (sv_addr==NULL) return 0;
    if (size<=0) size = (int)strlen(smsg);
    cc = sendto(sock, smsg, size, 0, (struct sockaddr*)sv_addr, sizeof(*sv_addr));

    return cc;
}


/**
受信できるまで最大 tm 秒待ってから，UDP (IPv4) のデータを受信する．

@param      sock     ソケット記述子
@param[out] rmsg     受信データの格納先
@param      size     rmsg の大きさ（バイト）
@param[out] sv_addr  送信元のアドレスの格納先
@param      tm       待ち時間（秒）
@return 受信した長さ（バイト）
@retval JBXL_NET_RECV_TIMEOUT  時間内に受信できない
*/
int  udp_recv_wait_sockaddr_in(int sock, char* rmsg, int size, struct sockaddr_in* sv_addr, int tm)
{
    int  cc;

    if (recv_wait(sock, tm)) {
        cc = udp_recv_sockaddr_in(sock, rmsg, size, sv_addr); 
    }
    else {
        return JBXL_NET_RECV_TIMEOUT;
    }
    return cc;
}


/**
struct sockaddr_in  get_sockaddr_in(char* hostname, unsigned short cport)

ホスト名とポート番号から IPv4 の sockaddr_in 構造体を作る．gethostbyname() を使うのでスレッドセーフではない．

@param  hostname  ホスト名または IPv4 アドレスの文字列
@param  cport     ポート番号（ホストのバイト順）
@return sockaddr_in 構造体．名前を解決できない場合は，全て 0（sin_family も 0）の構造体．
*/
struct sockaddr_in  get_sockaddr_in(char* hostname, unsigned short cport)
{
    struct sockaddr_in  ss_addr;
    struct hostent *shost;

    // Serverの情報を ss_addrに格納
    memset(&ss_addr, 0, sizeof(ss_addr));
    shost = gethostbyname(hostname);
    if (shost==NULL) return ss_addr;

    ss_addr.sin_family = AF_INET;
    ss_addr.sin_port   = htons(cport);
    memcpy(&(ss_addr.sin_addr), shost->h_addr, shost->h_length);

    return ss_addr;
}


/**
struct sockaddr_in  get_sockaddr_in_bynum(char* ipnum, unsigned short cport)

数値の IPv4 アドレスとポート番号から sockaddr_in 構造体を作る．

@param  ipnum  IPv4 アドレス．ネットワークバイト順の 4Byte（文字列ではない）．NULL は不可
@param  cport  ポート番号（ホストのバイト順）
@return sockaddr_in 構造体
*/
struct sockaddr_in  get_sockaddr_in_bynum(char* ipnum, unsigned short cport)
{
    struct sockaddr_in  ss_addr;

    memset(&ss_addr, 0, sizeof(ss_addr));
    ss_addr.sin_family = AF_INET;
    ss_addr.sin_port   = htons(cport);
    memcpy(&(ss_addr.sin_addr), ipnum, 4);

    return ss_addr;
}


/**
struct sockaddr_in  get_local_sockaddr_in(unsigned short cport)

自分自身（127.0.0.1）の sockaddr_in 構造体を作る．IPv4 専用．

@param  cport  ポート番号（ホストのバイト順）
@return sockaddr_in 構造体．失敗した場合は全て 0 の構造体．
*/
struct sockaddr_in  get_local_sockaddr_in(unsigned short cport)
{
    struct sockaddr_in  ss_addr;
    struct hostent *shost;

    // localhost の情報を ss_addrに格納
    shost = gethostbyname("127.0.0.1");

    memset(&ss_addr, 0, sizeof(ss_addr));
    if (shost==NULL) return ss_addr;
    ss_addr.sin_family = AF_INET;
    ss_addr.sin_port   = htons(cport);
    memcpy(&(ss_addr.sin_addr), shost->h_addr, shost->h_length);

    return ss_addr;
}


/**
char*  get_ipaddr_ipv4(struct in_addr sin_addr)

in_addr構造体から IPアドレスを獲得する．

@param  sin_addr  sockaddr_in 構造体の sin_addr メンバ．
@return IPアドレス(文字列)へのポインタ．要 free

@code
   struct sockaddr_in addr
   .........;
   ipaddr = get_ipaddr_ipv4(addr.sin_addr); 
@endcode
*/
char*  get_ipaddr_ipv4(struct in_addr sin_addr)
{
    char* ip;
    unsigned char* pp;

    pp = (unsigned char*)&(sin_addr);
    if (pp[0]==0) return NULL;

    ip = (char*)malloc(16);
    if (ip==NULL) return NULL;
    memset(ip, 0, 16);

    snprintf(ip, 16, "%d.%d.%d.%d", pp[0], pp[1], pp[2], pp[3]);

    return ip;
}


/**
unsigned char*  get_ipaddr_num_ipv4(struct in_addr sin_addr)

in_addr 構造体から IPアドレスを獲得する．

@param  sin_addr  sockaddr_in 構造体の sin_addr メンバ．
@return IPアドレス(バイナリ)へのポインタ（長さ4byte）．要 free

@code
    struct sockaddr_in addr
    .........;
    ipaddr = get_ipaddr_num(addr.sin_addr); 
@endcode
*/
unsigned char*  get_ipaddr_num_ipv4(struct in_addr sin_addr)
{
    unsigned char* ip;
    unsigned char* pp;

    ip = (unsigned char*)malloc(4);
    if (ip==NULL) return NULL;

    pp = (unsigned char*)&(sin_addr);
    memcpy(ip, pp, 4);

    return ip;
}


/**
void  udp_hole_punching_sockaddr_in(int sock, struct sockaddr_in addr, int nm)

sock を使って，addrへ nmバイトの NULLデータを送信する．

@param  sock ソケット記述子
@param  addr 相手のホストの情報が格納されて sockaddr_in 構造体
@param  nm   送信するデータ(NULL)の長さ
*/
void  udp_hole_punching_sockaddr_in(int sock, struct sockaddr_in addr, int nm)
{
    char data[LBUF];

    if (nm<=0) nm = 4;                // for SLVoice
    else if (nm>LBUF) nm = LBUF;

    memset(data, 0, nm);
    udp_send_sockaddr_in(sock, data, nm, &addr);

    return;
}


/** @def  get_ipaddr_byname_ipv4

ホスト名から IPv4 アドレスを獲得する．
*/


/** @def  get_localip_bydest_ipv4

接続先を指定して，そこへ接続する インターフェイスのIPアドレスを得る．自分自身の IPアドレスを得るもう一つの方法．
*/


/** @def  get_myipaddr_num_ipv4

ループバックでないインターフェイスのIPアドレスとネットマスクを返す．@n
*/


/** @def  get_myipaddr_ipv4

ループバックでないインターフェイスのIPアドレスと ネットマスクを返す．@n
ネットマスクが必要ないなら get_localip_ipv4() を使用しても良い．
*/


/** @def  get_mynetaddr_ipv4

自分のネットワークアドレスを返す
*/


/** @def  get_mynetaddr_num_ipv4

自分のネットワークアドレスを返す
*/


/** @def  is_same_network_num_ipv4

数字型アドレス が同じネットワークに属しているかどうかチェックする．
*/


/** @def  is_same_network

文字型アドレス が同じネットワークに属しているかどうかチェックする．@n
アドレスはFQDNでも可．
*/


/** @def  to_address_num8_ipv4

文字型のアドレス [IPアドレス]/[ネットマスク] (例：202.26.159.140/255.255.255.0）を
数字型のアドレス（unsigned char* num[8]）8Byte へ変換する．

省略された場所は 0とみなされる（例：202.26/255 → 202.26.0.0/255.0.0.0） @n
ネットマスク部全体が省略された場合は IPアドレス部に依存する．(202.26. → 202.26.0.0/255.255.0.0) @n
CIDER形式にも対応．ただし，ネットマスク部の妥当性はチェックしない．
*/


/** @def  to_address_char8_ipv4

数字型の IPアドレス n 8Byteを文字型の　[IPアドレス]/[ネットマスク]　に変換する．

n は必ずネットマスクの情報を含み，長さが 8Byteでないといけない．8Byteより少ない場合は
恐らくセグメンテーションエラーを起こす．@n
to_address_num8()と対で使うのが安全．
*/


/** @def  to_address_num4_ipv4

文字型のアドレス [IPアドレス] (例：202.26.159.140）を
数字型のアドレス（unsigned char* num[4]）4Byte へ変換する．

省略された場所は 0とみなされる（例：202.26 → 202.26.0.0）
*/


/** @def  to_address_char4_ipv4

数字型の IPアドレス 4Byteを文字型の [IPアドレス] に変換する．

IPアドレスは必ず長さが 4Byte（32bit）でないといけない．4Byteより少ない場合は恐らくセグメンテーションエラーを起こす．@n
to_address_num4() と対で使うのが安全．
*/

