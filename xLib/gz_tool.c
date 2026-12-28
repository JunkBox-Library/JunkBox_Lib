/**
@brief   ZLIB圧縮用ライブラリ
@file    gz_tool.c
@author  Fumi.Iseki (C)

@attention
このプログラムは zlib を使用しています．@n
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif

#include <limits.h>
#include <stdint.h>
#include <errno.h>
#ifndef WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

#include "gz_tool.h"
#include "jbxl_state.h"


#ifndef  DISABLE_ZLIB 


////////////////////////////////////////////////////////////////////////////////////////////////
//

/**
Buffer  gz_decode_data(Buffer enc)

gzipデータ encを解凍して返す．データエラーが発生しても，解凍可能なところまでは解凍する．@n

@param  enc  解凍する gzipデータが格納された Buffer変数．
@return 解凍データが格納された Buffer変数．
*/
Buffer  gz_decode_data(Buffer enc)
{
    Buffer result = init_Buffer();
    if (enc.buf==NULL || enc.vldsz<=0) return result;

    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (inflateInit2(&stream, 47)!=Z_OK) return result;
    unsigned char output[BUFSZ];
    stream.next_in = enc.buf;
    stream.avail_in = (uInt)enc.vldsz;
    int status;
    do {
        stream.next_out = output;
        stream.avail_out = sizeof(output);
        status = inflate(&stream, Z_NO_FLUSH);
        int produced = (int)(sizeof(output)-stream.avail_out);
        if (produced>0 && cat_b2Buffer(output, &result, produced)<0) {
            status = Z_MEM_ERROR;
            break;
        }
        if (status==Z_STREAM_END && stream.avail_in>0) status = inflateReset(&stream);
    } while (status==Z_OK);
    inflateEnd(&stream);
    if (status!=Z_STREAM_END) result.state = JBXL_ERROR;
    else if (result.buf==NULL) result = make_Buffer(0);
    return result;
}


/**
Buffer  gz_decode_data_limit(Buffer enc, size_t max_output)

gzip/zlib データ encを解凍して返す．解凍後のデータの大きさは max_output バイト以下に制限される．@n
gz_decode_data() と異なり，成功した場合だけ解凍データを返す．失敗した場合は途中までの解凍データも返さない．

- gzip と zlib の形式を自動判別する（inflateInit2() の windowBits 47）．
- 圧縮データの後に続く別の圧縮メンバ（gzip/zlib）も続けて解凍する（gz_decode_data() と同じ）．
  ただし max_output は全てのメンバの解凍データの合計に適用される（メンバ毎にリセットしない）．
  メンバの後に圧縮データではない余分なデータ（0x00 の詰め物を含む）がある場合は破損とする．
- max_output が 0 の場合は，解凍データが空（0バイト）の場合だけ成功する．0 は無制限を意味しない．
- inflate() が出力したデータは，追加する前に累積サイズを max_output と比較し，超えた場合は直ちに中止する．
  一度の inflate() の出力は max_output の残り +1 バイト以下に制限されるので，内部の一時領域も max_output を大きく超えない．
  解凍データの領域は実際の出力に応じて拡張され，max_output +1 バイトを超えて確保されることは無い．
- 入力 enc は変更も解放もしない（所有権は呼び出し側に残る）．

@param  enc         解凍する gzip/zlib データが格納された Buffer変数．enc.vldsz バイトを解凍する（0 <= vldsz <= bufsz）．
@param  max_output  解凍後のデータの最大バイト数（終端の 0x00 は含まない）．GZ_DECODE_LIMIT_MAX 以下．

@return 解凍データが格納された Buffer変数．成功した場合は state が JBXL_NORMAL で，vldsz が解凍データの大きさ（0 の場合もある）．
        buf[vldsz] は 0x00 となる．呼び出し側で free_Buffer() する．
@return 失敗した場合は buf が NULL，vldsz が -1 で，state に以下の負の値が入る．
@retval JBXL_ARGS_ERROR         @b state 引数が不正（enc.buf が NULL，enc.vldsz < 0，enc.vldsz > enc.bufsz，max_output > GZ_DECODE_LIMIT_MAX）
@retval JBXL_NODATA             @b state 入力データが空（enc.vldsz == 0）
@retval JBXL_TOOLS_BUFSZ_ERROR  @b state 解凍データが max_output を超える
@retval JBXL_INCOMPLETE         @b state 圧縮データが途中で切れている
@retval JBXL_ERROR              @b state 圧縮データが壊れている（zlib のデータエラー，辞書が必要，余分なデータ，解凍が進まない等）
@retval JBXL_MALLOC_ERROR       @b state メモリの確保に失敗した
*/
Buffer  gz_decode_data_limit(Buffer enc, size_t max_output)
{
    Buffer result = init_Buffer();
    if (enc.buf==NULL || enc.vldsz<0 || enc.bufsz<0 || enc.vldsz>enc.bufsz || max_output>GZ_DECODE_LIMIT_MAX) {
        result.state = JBXL_ARGS_ERROR;
        return result;
    }
    if (enc.vldsz==0) {
        result.state = JBXL_NODATA;
        return result;
    }

    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    int status = inflateInit2(&stream, 47);
    if (status!=Z_OK) {
        result.state = (status==Z_MEM_ERROR) ? JBXL_MALLOC_ERROR : JBXL_ERROR;
        return result;
    }

    unsigned char  chunk[BUFSZ];
    unsigned char* out = NULL;      // 解凍データ（out[cap] まで確保する）
    size_t cap   = 0;
    size_t len   = 0;
    int    state = JBXL_NORMAL;

    stream.next_in  = enc.buf;
    stream.avail_in = (uInt)enc.vldsz;          // 0 < vldsz <= INT_MAX
    while (1) {
        size_t remain = max_output - len;       // len <= max_output
        size_t room = sizeof(chunk);
        if (room>remain) room = remain + 1;     // 上限を 1バイトでも超えれば検出できる大きさ（>= 1）
        stream.next_out  = chunk;
        stream.avail_out = (uInt)room;
        uInt avail_in = stream.avail_in;

        status = inflate(&stream, Z_NO_FLUSH);
        size_t produced = room - (size_t)stream.avail_out;
        if (produced>remain) {                  // 追加する前に検査する
            state = JBXL_TOOLS_BUFSZ_ERROR;
            break;
        }
        if (produced>0) {
            if (produced>cap-len) {             // 領域の拡張（max_output を超えない）
                size_t need = len + produced;   // <= max_output
                size_t ncap = (cap<BUFSZ) ? BUFSZ : cap;
                if (ncap<=max_output/2) ncap *= 2;
                else ncap = max_output;
                if (ncap<need) ncap = need;
                unsigned char* tmp = (unsigned char*)realloc(out, ncap + 1);
                if (tmp==NULL) {
                    state = JBXL_MALLOC_ERROR;
                    break;
                }
                out = tmp;
                cap = ncap;
            }
            memcpy(out + len, chunk, produced);
            len += produced;
        }

        if (status==Z_STREAM_END) {
            if (stream.avail_in==0) break;      // 正常終了
            if (inflateReset(&stream)!=Z_OK) {  // 次の圧縮メンバ
                state = JBXL_ERROR;
                break;
            }
            continue;
        }
        if (status==Z_OK) {
            if (produced==0 && stream.avail_in==avail_in) {     // 解凍が進まない（通常は起こらない）
                state = JBXL_ERROR;
                break;
            }
            continue;
        }
        if (status==Z_BUF_ERROR) state = (stream.avail_in==0) ? JBXL_INCOMPLETE : JBXL_ERROR;
        else if (status==Z_MEM_ERROR) state = JBXL_MALLOC_ERROR;
        else state = JBXL_ERROR;                // Z_DATA_ERROR, Z_NEED_DICT, Z_STREAM_ERROR
        break;
    }
    inflateEnd(&stream);

    if (state!=JBXL_NORMAL) {
        if (out!=NULL) free(out);
        result.state = state;
        return result;
    }
    if (out==NULL) {                            // 解凍データが空
        result = make_Buffer(0);
        if (result.buf==NULL) {
            result = init_Buffer();
            result.state = JBXL_MALLOC_ERROR;
        }
        return result;
    }
    out[len] = '\0';
    result.buf   = out;
    result.bufsz = (int)cap;                    // cap <= max_output <= GZ_DECODE_LIMIT_MAX
    result.vldsz = (int)len;
    result.state = JBXL_NORMAL;
    return result;
}


/**
deflateデータを gzipのデータ構造に変換する．

zlibの関数群は deflateを自動判別するようなので，zlibの関数を直接使用する場合はこの関数は必要ない．@n
ファイルとして保存する場合は，gzipの headerとtailerを付加する必要があるが，圧縮前のCRC32とISIZEは通常は計算できない．@n
従ってこの headerと tailerを付加したファイルは gunzuipコマンドでは解凍できない．zcat はエラーを出すが，解凍自体は可能．@n
headerと tailerを付加しても，zlibの関数群では使用可能@n

@param[in,out] def 変換する deflateのデータが保存された Buffer変数へのポインタ．
                   変換に成功した場合は gzipのデータに置き換わる．deflateのデータでない場合や，
                   メモリ不足で変換できなかった場合は変更しない．
@sa http://www.ietf.org/rfc/rfc1952.txt
*/
void  deflate2gzip(Buffer* def)
{
    unsigned char gzip_header[] = { 0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff};
    unsigned char gzip_tailer[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};    // CRC32 4Byte, ISIZE 4Byte

    Buffer gzp = init_Buffer();

    if (def==NULL || def->buf==NULL || def->vldsz<2 || def->vldsz>INT_MAX-18) return;
    if (def->buf[0]==GZIP_DEFLATE_ID1 && def->buf[1]==GZIP_DEFLATE_ID2) {
        gzp = make_Buffer(def->vldsz+16);
        if (gzp.buf==NULL) return;
        if (cat_b2Buffer(gzip_header, &gzp, 10)<0 ||
            cat_b2Buffer(def->buf+2, &gzp, def->vldsz-2)<0 ||
            cat_b2Buffer(gzip_tailer, &gzp, 8)<0) {
            free_Buffer(&gzp);              // 元のデータは残す
            return;
        }
        free_Buffer(def);
        *def = gzp;
    }

    return;
}



////////////////////////////////////////////////////////////////////////////////////////////////
// FILE I/O
// 

/**
int  gz_decode_fp(FILE* infp, FILE* otfp)

gzipファイル infpを解凍して otfpへ書き込む．入力や書き込みのエラーは負の値で返す．

@param  infp 解凍する gzipファイルのファイルポインタ．
@param  otfp 解凍されたファイルのファイルポインタ．
@return 書き込んだファイルのサイズ．
*/
int  gz_decode_fp(FILE* infp, FILE* otfp)
{
    if (infp==NULL || otfp==NULL) return JBXL_ARGS_ERROR;

    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (inflateInit2(&stream, 47)!=Z_OK) return JBXL_ERROR;
    unsigned char input[LBUF], output[BUFSZ];
    int result = JBXL_FILE_READ_ERROR;
    int complete = FALSE;
    int total = 0;
    for (;;) {
        if (stream.avail_in==0) {
            size_t count = fread(input, 1, sizeof(input), infp);
            if (count==0) {
                if (complete && !ferror(infp)) result = total;
                break;
            }
            stream.next_in = input;
            stream.avail_in = (uInt)count;
        }
        if (complete) {
            if (inflateReset(&stream)!=Z_OK) break;
            complete = FALSE;
        }
        stream.next_out = output;
        stream.avail_out = sizeof(output);
        int status = inflate(&stream, Z_NO_FLUSH);
        size_t count = sizeof(output)-stream.avail_out;
        if (count>(size_t)(INT_MAX-total)) {
            result = JBXL_TOOLS_BUFSZ_ERROR;
            break;
        }
        if (count>0 && fwrite(output, 1, count, otfp)!=count) {
            result = JBXL_FILE_WRITE_ERROR;
            break;
        }
        total += (int)count;
        if (status==Z_STREAM_END) complete = TRUE;
        else if (status!=Z_OK) break;
    }
    inflateEnd(&stream);
    return result;
}


/*
int  gz_encode_gzfp(FILE* fp, gzFile* gf)

ファイル fpを圧縮して gzipファイル gfへ保存する．fread() で読んで，gzwrite() で書き込む．

@param  fp 読み込み用の通常ファイルへのポインタ．
@param  gf 書き込み用のgzipファイルへのポインタ．
@return 読み込んだファイルのサイズ．
*/
int  gz_encode_gzfp(FILE* fp, gzFile* gf)
{
    if (fp==NULL || gf==NULL || *gf==NULL) return JBXL_ARGS_ERROR;

    unsigned char buf[RECVBUFSZ];
    size_t total = 0;
    size_t count;
    while ((count=fread(buf, 1, sizeof(buf), fp))>0) {
        if (count>INT_MAX-total) return JBXL_TOOLS_BUFSZ_ERROR;
        if (gzwrite(*gf, buf, (unsigned int)count)!=(int)count) return JBXL_FILE_WRITE_ERROR;
        total += count;
    }
    return ferror(fp) ? JBXL_FILE_READ_ERROR : (int)total;
}


/**
int  gz_decode_gzfp(gzFile* gf, FILE* fp)

gzip ファイル gfを解凍して ファイル fpへ保存する． gzread()で読んで fwrite()で書き込む．

@param  gf 読み込み用の gzipファイルへのポインタ．
@param  fp 書き込み用の通常ファイルへのポインタ．
@return 書き込んだファイルのサイズ．
@retval JBXL_ARGS_ERROR        引数が NULL
@retval JBXL_FILE_READ_ERROR   gzread() に失敗した（gzipデータが壊れている場合を含む）．
@retval JBXL_FILE_WRITE_ERROR  fwrite() に失敗した．
@retval JBXL_TOOLS_BUFSZ_ERROR サイズが int の範囲を超えた．
*/
int  gz_decode_gzfp(gzFile* gf, FILE* fp)
{
    int  cc, sz;
    unsigned char buf[RECVBUFSZ];

    if (gf==NULL || *gf==NULL || fp==NULL) return JBXL_ARGS_ERROR;

    sz = 0;
    cc = gzread(*gf, (voidp)buf, RECVBUFSZ);
    while(cc>0) {
        if (cc>INT_MAX-sz) return JBXL_TOOLS_BUFSZ_ERROR;
        if (fwrite(buf, cc, 1, fp)!=1) return JBXL_FILE_WRITE_ERROR;
        sz += cc;
        cc = gzread(*gf, (voidp)buf, RECVBUFSZ);
    }
    if (cc<0) return JBXL_FILE_READ_ERROR;

    return sz;
}


/**
int  gz_encode_file(const char* fmfn, const char* tofn)

ファイル fmfnを圧縮して gzipファイル tofnへ保存する．fread()で読んで，gzwrite()で書き込む．

@param  fmfn 圧縮するファイル名
@param  tofn 圧縮された gzip ファイル名
@return 読み込んだファイル(fmfn)のサイズ．
*/
int  gz_encode_file(const char* fmfn, const char* tofn)
{
    if (fmfn==NULL || tofn==NULL) return JBXL_ARGS_ERROR;
    FILE* fp = fopen(fmfn, "rb");
    if (fp==NULL) return JBXL_FILE_OPEN_ERROR;
    gzFile out = gzopen(tofn, "wb");
    if (out==NULL) {
        fclose(fp);
        return JBXL_FILE_DESTOPEN_ERROR;
    }

    int result = gz_encode_gzfp(fp, &out);
    if (gzclose(out)!=Z_OK && result>=0) result = JBXL_FILE_WRITE_ERROR;
    fclose(fp);
    return result;
}


/**
int  gz_decode_file(const char* fmfn, const char* tofn)

gzipファイル fmfnを解凍して ファイル tofnへ保存する．

@param  fmfn 解凍する gzipファイル名
@param  tofn 解凍されたファイル名
@return 書き込んだファイル(tofn)のサイズ．
*/
int  gz_decode_file(const char* fmfn, const char* tofn)
{
    if (fmfn==NULL || tofn==NULL) return JBXL_ARGS_ERROR;
    FILE* infp;
    FILE* otfp;

    infp = fopen(fmfn, "rb");
    if (infp==NULL) return JBXL_FILE_OPEN_ERROR;

    otfp = fopen(tofn, "wb");
    if (otfp==NULL) {
        fclose(infp);
        return JBXL_FILE_DESTOPEN_ERROR;
    }

    int sz = gz_decode_fp(infp, otfp);

    fclose(infp);
    if (fclose(otfp)!=0 && sz>=0) return JBXL_FILE_WRITE_ERROR;

    return sz;

/*
    int  cc, sz;
    unsigned char buf[RECVBUFSZ];
    gzFile gf;
    FILE*  fp;

    gf = gzopen(fmfn, "rb");
    if (gf==NULL) return JBXL_FILE_OPEN_ERROR;

    fp = fopen(tofn, "wb");
    if (fp==NULL) {
        gzclose(gf);
        return JBXL_FILE_DESTOPEN_ERROR;
    }

    memset(buf, 0, RECVBUFSZ);
    sz = cc = gzread(gf, (voidp)buf, RECVBUFSZ);
    while(cc>0) {
        fwrite(buf, cc, 1, fp);
        memset(buf, 0, cc);
        cc = gzread(gf, (voidp)buf, RECVBUFSZ);
        sz += cc;
    }

    gzclose(gf);    
    fclose(fp);

    return sz;
*/
}


/*
ファイル src の名前を dst に変える．dst が既にあれば置き換える．
Windows の rename() は dst が存在すると失敗するので MoveFileEx() を使う．

@retval 0  成功
@retval -1 失敗
*/
static int  replace_file(const char* src, const char* dst)
{
#ifdef WIN32
    return MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) ? 0 : -1;
#else
    return rename(src, dst)==0 ? 0 : -1;
#endif
}


/**
int  gz_decode_file_replace(const char* fn, const char* tempdir)

gzipファイル fnを解凍して，通常のファイルで置き換える．

作業ファイルは create_temp_file() で新規に作成する（既存のファイルやシンボリックリンクには書き込まない）．
POSIX では置き換え後のファイルの許可属性を元のファイルに合わせる．

@param  fn 解凍する gzipファイル名
@param  tempdir 作業用ディレクトリ．NULL の場合は fn と同じディレクトリ（名前の変更が同じファイルシステム内で済む）．

@attention 作業ファイルは排他作成するが，fn の読み込みと置き換えはパス名で行う．fn のディレクトリと tempdir には，
           第三者がファイルを作成・差し替えできないディレクトリ（共有の /tmp などではなく，自分だけが書き込めるディレクトリ）を指定すること．

@return 書き込んだファイル(tofn)のサイズ．
*/
int  gz_decode_file_replace(const char* fn, const char* tempdir)
{
    int   cc;
    char* tempfn = NULL;
    char* fndir  = NULL;

    if (fn==NULL) return JBXL_ARGS_ERROR;
    if (tempdir==NULL) {
        fndir = get_file_path(fn);              // fn にディレクトリが無ければ NULL（カレントディレクトリ）
        tempdir = fndir;
    }

    FILE* otfp = create_temp_file(tempdir, 16, &tempfn);
    freeNull(fndir);
    if (otfp==NULL) return JBXL_FILE_DESTOPEN_ERROR;

    FILE* infp = fopen(fn, "rb");
    if (infp==NULL) {
        fclose(otfp);
        unlink(tempfn);
        free(tempfn);
        return JBXL_FILE_OPEN_ERROR;
    }

    cc = gz_decode_fp(infp, otfp);
    fclose(infp);
    if (fclose(otfp)!=0 && cc>=0) cc = JBXL_FILE_WRITE_ERROR;

#ifndef WIN32
    if (cc>=0) {
        struct stat st;
        if (stat(fn, &st)==0) chmod(tempfn, st.st_mode & 07777);
    }
#endif

    if (cc>=0 && replace_file(tempfn, fn)!=0) cc = JBXL_FILE_WRITE_ERROR;
    if (cc<0) unlink(tempfn);
    free(tempfn);

    return cc;
}


int  is_gz_data(Buffer enc)
{
    if (enc.vldsz<2) return FALSE;

    if (enc.buf[0]==0x1f && enc.buf[1]==0x8b) return TRUE;
    return FALSE;
}




////////////////////////////////////////////////////////////////////////////////////////////////
// tiny Tar

#ifndef WIN32
static int  tar_write_entry(int root, char* path, const unsigned char* data, size_t size, int directory, mode_t mode)
{
    if (*path=='/' || strchr(path, '\\')!=NULL) return FALSE;

    int dir = dup(root);
    if (dir<0) return FALSE;
    int result = FALSE;
    char* part = path;
    while (part!=NULL) {
        char* next = strchr(part, '/');
        if (next!=NULL) *next++ = '\0';
        if (!strcmp(part, "..")) break;
        if (*part=='\0' || !strcmp(part, ".")) {
            if (next==NULL) result = directory;
            part = next;
            continue;
        }

        if (next!=NULL || directory) {
            if (mkdirat(dir, part, mode)!=0 && errno!=EEXIST) break;
            int child = openat(dir, part, O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
            if (child<0) break;
            close(dir);
            dir = child;
            if (next==NULL) result = TRUE;
        }
        else {
            int fd = openat(dir, part, O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW, mode&0666);
            if (fd<0) break;
            FILE* out = fdopen(fd, "wb");
            if (out==NULL) close(fd);
            else {
                size_t written = fwrite(data, 1, size, out);
                int closed = fclose(out);
                result = (written==size && closed==0);
            }
            if (!result) unlinkat(dir, part, 0);
        }
        part = next;
    }
    close(dir);
    return result;
}


static int  tar_entry_size(const char* field, size_t length, size_t* size)
{
    size_t result = 0;
    size_t i = 0;
    while (i<length && field[i]==' ') i++;
    while (i<length && field[i]>='0' && field[i]<='7') {
        unsigned int digit = field[i++]-'0';
        if (result>(SIZE_MAX-digit)/8) return FALSE;
        result = result*8+digit;
    }
    while (i<length && (field[i]==' ' || field[i]=='\0')) i++;
    if (i!=length) return FALSE;
    *size = result;
    return TRUE;
}
#endif


void  extract_tTar(Buffer tardata, Buffer prefix, mode_t mode)
{
#ifndef WIN32
    if (tardata.buf==NULL || tardata.vldsz<512 || prefix.buf==NULL) return;

    int root = open((char*)prefix.buf, O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if (root<0) return;

    char* long_name = NULL;
    size_t remaining = (size_t)tardata.vldsz;
    const unsigned char* entry = tardata.buf;
    while (remaining>=512 && *entry!='\0') {
        Tar_Header header;
        memcpy(&header, entry, sizeof(header));
        entry += 512;
        remaining -= 512;

        size_t size;
        if (!tar_entry_size(header.size, sizeof(header.size), &size) || size>remaining) break;
        size_t padding = (512-size%512)%512;
        if (padding>remaining-size) break;

        char type = header.typeflag[0];
        if (type=='L') {
            free(long_name);
            const unsigned char* end = (const unsigned char*)memchr(entry, '\0', size);
            long_name = end==NULL ? NULL : strndup((const char*)entry, (size_t)(end-entry));
            if (long_name==NULL) break;
        }
        else {
            if (type=='\0' || type=='0' || type=='5') {
                char path[sizeof(header.prefix)+sizeof(header.name)+2];
                if (header.prefix[0]!='\0') {
                    snprintf(path, sizeof(path), "%.*s/%.*s",
                             (int)sizeof(header.prefix), header.prefix, (int)sizeof(header.name), header.name);
                }
                else snprintf(path, sizeof(path), "%.*s", (int)sizeof(header.name), header.name);
                if (!tar_write_entry(root, long_name==NULL ? path : long_name, entry, size, type=='5', mode)) {
                    PRINT_MESG("WARNING: extract_tTar: entry rejected.\n");
                }
            }
            free(long_name);
            long_name = NULL;
        }
        entry += size+padding;
        remaining -= size+padding;
    }
    free(long_name);
    close(root);
#else
    UNUSED(tardata);
    UNUSED(prefix);
    UNUSED(mode);
    PRINT_MESG("WARNING: extract_tTar: safe extraction is unavailable on this platform.\n");
#endif
}

void  extract_tTar_file(const char* fn)
{
    UNUSED(fn);

    return;
}


#endif
