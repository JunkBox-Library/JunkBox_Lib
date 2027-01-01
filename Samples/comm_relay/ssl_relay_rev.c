/**
@brief    ssl_relay.c の改良版．待ち時間の延長，送信の完了の確認，エラー処理を追加した SSL/TLS の中継プログラム
@file     ssl_relay_rev.c
*/

/*  
  SSL Relay Program     ssl_relay v 1.0
*/




#include "tools.h"
#include "network.h"

#include "ssl_tool.h"

#include <errno.h>


// select() で受信を待つ最大時間 (秒)．1回の select() でこの時間内にどちらのソケットにも受信が無ければ中継を終了する．
#ifndef TIME_OUT
#define TIME_OUT 600
#endif


void ssl_relay(int sofd, char* hostname, int cport);


static int debugMode = OFF;


int main(int argc, char** argv)
{
    int  i, err, nbyte, sport, cport;
    int  sofd, nsofd, cofd, cdlen;
    char *p, hostname[LNAME], portno[7];
    char rmsg[BUFSZ], fbuf[BUFSZ];
    struct sockaddr_in  sv_addr, cl_addr;

    if (argc<2) {
        fprintf(stderr,"Usage... %s host_name[:port] [port] [-d]\n",argv[0]);
        exit(0);
    }

    p = argv[1];
    i = 0;
    while(*p!='\0' && *p!=':' && i<LNAME-1) hostname[i++] = *(p++); 
    hostname[i] = '\0';
    if (*p=='\0') cport = 0;
    else          cport = atoi(++p);

    if (argc>=3) {
        sport = atoi(argv[2]);
        if (argc==4) {
            if (!strcmp("-d", argv[3])) debugMode = ON;
        }
    }
    else sport = cport;


    signal(SIGCLD, SIG_IGN);

    sofd  = tcp_server_socket(sport);
    if (sofd<0) {
        fprintf(stderr, "Cannot open server socket: port = %d\n", sport);
        exit(1);
    }
    while(1) {
        cdlen = sizeof(cl_addr);
        nsofd = accept(sofd, (struct sockaddr*)&cl_addr, (socklen_t*)&cdlen);
        if (nsofd<0) {
            if (errno==EINTR) continue;
            Error("accept");
        }

        if (fork()==0) {
            close(sofd);
            ssl_relay(nsofd, hostname, cport);
            exit(0);
        }
        close(nsofd);
    }

    socket_close(sofd);
}



// TCP で size バイトをすべて送る．送れなかった場合は FALSE．
static int  tcp_send_all(int sock, char* msg, int size)
{
    int done = 0;
    while (done<size) {
#ifdef MSG_NOSIGNAL
        int cc = send(sock, msg+done, size-done, MSG_NOSIGNAL);
#else
        int cc = send(sock, msg+done, size-done, 0);
#endif
        if (cc<0 && errno==EINTR) continue;
        if (cc<=0) return FALSE;
        done += cc;
    }
    return TRUE;
}


// SSL で size バイトをすべて送る．部分書き込みを有効にしていない場合，SSL_write() は全部を送るか失敗する．
static int  ssl_send_all(SSL* ssl, char* msg, int size)
{
    int done = 0;
    while (done<size) {
        int cc = SSL_write(ssl, msg+done, size-done);
        if (cc<=0) return FALSE;
        done += cc;
    }
    return TRUE;
}


void  ssl_relay(int sofd, char* hostname, int cport)
{
    int  i, nd, nm, cc, cofd;
    fd_set  mask;
    char msg[BUFSZ];
    struct timeval timeout;
    
    SSL* ssl;

    ssl_init();
    SSL_CTX* ctx = ssl_server_setup("cert.pem", "skey.pem", NULL);
    if (ctx==NULL) {
        socket_close(sofd);
        return;
    }
    // ssl_server_socket() の中で SSL_accept() まで済ませている．
    ssl = ssl_server_socket(sofd, ctx);
    if (ssl==NULL) {
        SSL_CTX_free(ctx);
        socket_close(sofd);
        return;
    }

    cofd = tcp_client_socket(hostname, cport);
    if (cofd<0) {
        ssl_close(ssl);
        SSL_CTX_free(ctx);
        socket_close(sofd);
        return;
    }

    nm = Max(sofd, cofd);

    while(1) {
        // SSL の内部に受信済みのデータがある場合は，ソケットを待たずに読む．
        int pending = SSL_pending(ssl)>0;
        if (!pending) {
            timeout.tv_sec  = TIME_OUT;
            timeout.tv_usec = 0;
            FD_ZERO(&mask); 
            FD_SET(sofd, &mask);
            FD_SET(cofd, &mask);
            nd = select(nm+1, &mask, NULL, NULL, &timeout);
            if (nd<0) {
                if (errno==EINTR) continue;     // シグナルによる中断だけは再試行する
                break;
            }
            if (nd==0) break;                   // select() が TIME_OUT 秒でタイムアウトした
        }

        if (!pending && FD_ISSET(cofd, &mask)) {
            cc = tcp_recv(cofd, msg, BUFSZ);
            if (cc<=0) break;
            if (!ssl_send_all(ssl, msg, cc)) break;
        }

        if (pending || FD_ISSET(sofd, &mask)) {
            cc = ssl_recv(ssl, msg, BUFSZ);
            if (cc<=0) break;
            if (!tcp_send_all(cofd, msg, cc)) break;
        }
    }

    SSL_CTX_free(ctx);
    ssl_close(ssl);
    socket_close(cofd);
    socket_close(sofd);

    return;
}
 





