#include  "tools++.h"

/**
@brief    ツールライブラリ for C++
@file     tools++.cpp
@author   Fumi.Iseki (C)
*/

#include  <fcntl.h>
#ifdef WIN32
    #include  <io.h>
#endif
#if defined(__linux__)
    #include  <sys/syscall.h>
    #ifndef  AT_FDCWD
        #define  AT_FDCWD  -100
    #endif
    #ifndef  RENAME_NOREPLACE
        #define  RENAME_NOREPLACE  (1 << 0)
    #endif
#endif


using namespace jbxl;


/////////////////////////////////////////////////////////////////////////////////////////////
// SafeOutputFile
//

#ifdef JBXL_SAFE_OUTPUT_TEST_HOOKS
int  jbxl::safe_output_test_fail_open    = 0;
int  jbxl::safe_output_test_fail_close   = 0;
int  jbxl::safe_output_test_fail_commit  = 0;
int  jbxl::safe_output_test_count_open   = 0;
int  jbxl::safe_output_test_count_close  = 0;
int  jbxl::safe_output_test_count_commit = 0;
void (*jbxl::safe_output_test_before_commit)(const char* path) = NULL;
int  jbxl::safe_output_test_link_errno    = 0;
int  jbxl::safe_output_test_rename2_errno = 0;
    #define  SAFE_OUTPUT_TEST_FAIL(kind)  (safe_output_test_fail_##kind>0 && ++safe_output_test_count_##kind==safe_output_test_fail_##kind)
#else
    #define  SAFE_OUTPUT_TEST_FAIL(kind)  (false)
#endif


/*
static int  _safe_output_target(const char* path)

出力先 path の種類を調べる．置き換えてよいのは通常のファイルとシンボリックリンク (リンク自体) だけ．

@retval 0   無い
@retval 1   通常のファイル
@retval 2   シンボリックリンク (Windows では再解析ポイント)．リンク自体を置き換える (リンク先には書き込まない)
@retval -1  置き換えない (ディレクトリ，FIFO，ソケット，デバイス等．Windows では読み取り専用の属性も)，又は調べられない．errno を設定する
*/
static int  _safe_output_target(const char* path)
{
#ifdef WIN32
    DWORD attr = GetFileAttributesA(path);
    if (attr==INVALID_FILE_ATTRIBUTES) {
        DWORD err = GetLastError();
        if (err==ERROR_FILE_NOT_FOUND || err==ERROR_PATH_NOT_FOUND) return 0;     // ディレクトリが無い場合は作成で失敗する
        errno = EACCES;
        return -1;
    }
    if (attr & FILE_ATTRIBUTE_DIRECTORY) { errno = EISDIR; return -1;}
    if (attr & FILE_ATTRIBUTE_DEVICE)    { errno = EINVAL; return -1;}
    if (attr & FILE_ATTRIBUTE_READONLY)  { errno = EACCES; return -1;}       // 従来の fopen() と同じく書き込まない
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) return 2;
    return 1;
#else
    struct stat st;
    if (lstat(path, &st)!=0) return (errno==ENOENT) ? 0 : -1;               // リンク先ではなくリンク自体を調べる
    if (S_ISREG(st.st_mode)) return 1;
    if (S_ISLNK(st.st_mode)) return 2;
    errno = S_ISDIR(st.st_mode) ? EISDIR : EINVAL;
    return -1;
#endif
}


/*
static FILE*  _safe_output_create_temp(const char* dir, size_t dlen, int mode, bool text, char** tmp)

dir の先頭の dlen 文字 (ディレクトリの部分．区切り文字を含む．0 ならカレントディレクトリ) のディレクトリに，他と重ならない
名前の一時ファイルを排他的に作成して (O_CREAT|O_EXCL．既存のファイルやシンボリックリンクには書き込まない) 開く．
POSIX の許可属性は open() の mode (umask が適用される)．Windows は _O_EXCL で作り，text の場合はテキストモードで開く．

@param[out] tmp  作成したファイルのパス．要 free．失敗した場合は NULL
@return 開いたファイルのポインタ．失敗した場合は NULL
*/
static FILE*  _safe_output_create_temp(const char* dir, size_t dlen, int mode, bool text, char** tmp)
{
    *tmp = NULL;
    for (int retry=0; retry<100; retry++) {
        char* name = randstr(16);
        if (name==NULL) return NULL;
        size_t nlen = strlen(name);
        char* fname = (char*)malloc(dlen + nlen + 1);
        if (fname==NULL) {
            ::free(name);
            return NULL;
        }
        memcpy(fname, dir, dlen);
        memcpy(fname + dlen, name, nlen + 1);
        ::free(name);

#ifdef WIN32
        UNUSED(mode);
        int fd = _open(fname, _O_WRONLY | _O_CREAT | _O_EXCL | (text ? _O_TEXT : _O_BINARY), _S_IREAD | _S_IWRITE);
#else
        UNUSED(text);
        int fd = ::open(fname, O_WRONLY | O_CREAT | O_EXCL, (mode_t)mode);
#endif
        if (fd<0) {
            int err = errno;
            ::free(fname);
            if (err==EEXIST) continue;      // 名前が重なった．別の名前で作り直す
            errno = err;
            return NULL;
        }
#ifdef WIN32
        FILE* fp = _fdopen(fd, text ? "w" : "wb");
        if (fp==NULL) _close(fd);
#else
        FILE* fp = fdopen(fd, "wb");
        if (fp==NULL) ::close(fd);
#endif
        if (fp==NULL) {
            remove(fname);
            ::free(fname);
            return NULL;
        }
        *tmp = fname;
        return fp;
    }
    errno = EEXIST;
    return NULL;
}


/**
FILE*  SafeOutputFile::open(const char* fname, bool text)

fname を書き込み用に開く．新規の場合も既存のファイルを置き換える場合も，同じディレクトリに排他的に作成した一時ファイルに書き，
commit() で fname に確定する．前に開いていたファイルは確定せずに破棄する (discard())．

- 置き換えるのは通常のファイルとシンボリックリンク (リンク自体) だけ．ディレクトリ，FIFO，ソケット，デバイス等の既存の
  パスと，書き込みが許可されていないファイルは置き換えずに失敗する (NULL)．
- 一時ファイルの許可属性 (POSIX): 新規とシンボリックリンクの置き換えは 0666 で作成する (umask が適用されるので，従来の
  fopen(fname, "w") の新規のファイルと同じ)．既存の通常のファイルの置き換えは 0600 で作成し，close() でそのファイルの下位 9 ビットにする．
- ディレクトリの区切り: POSIX では '/' だけ ('\\' は通常のファイル名の文字)．Windows では '/'，'\\' と ':' (ドライブ)．

@param  fname  出力するファイルのパス
@param  text   テキストモードで開く (Windows の改行の変換．従来の fopen(fname, "w") と同じ)．POSIX では違いは無い
@return 開いたファイルのポインタ．fclose() せずに，close() と commit() (又は discard()) を使う．失敗した場合は NULL
*/
FILE*  SafeOutputFile::open(const char* fname, bool text)
{
    discard();
    if (fname==NULL || fname[0]=='\0') return NULL;
    if (SAFE_OUTPUT_TEST_FAIL(open)) return NULL;

    size_t len = strlen(fname);
    path = (char*)malloc(len + 1);
    if (path==NULL) return NULL;
    memcpy(path, fname, len + 1);

    int kind = _safe_output_target(path);
    if (kind<0) return NULL;

    int mode = 0666;            // 新規とシンボリックリンクの置き換え: umask が適用される
    if (kind==1) {
#ifndef WIN32
        if (access(path, W_OK)!=0 && errno==EACCES) return NULL;   // 従来の fopen() が失敗するファイルは置き換えない
        struct stat st;
        if (lstat(path, &st)!=0) return NULL;
        keep_mode = (int)(st.st_mode & 0777);
#endif
        mode = 0600;            // 書き込み中は他のユーザーに読み書きを許さない
    }
    replace = (kind>0);

    size_t dlen = len;
#ifdef WIN32
    while (dlen>0 && path[dlen-1]!='/' && path[dlen-1]!='\\' && path[dlen-1]!=':') dlen--;
#else
    while (dlen>0 && path[dlen-1]!='/') dlen--;
#endif
    fp = _safe_output_create_temp(path, dlen, mode, text, &tmp_path);
    return fp;
}


/**
bool  SafeOutputFile::close(void)

書き込みを終えたファイルを閉じる．fflush()，ferror()，fclose() のいずれかが失敗した場合は false．
既存の通常のファイルを置き換える場合は，閉じる前にその許可属性 (open() の時の下位 9 ビット) を一時ファイルに設定する (POSIX)．
失敗した場合も二重には閉じない．ファイルは確定しない (commit() を呼ぶ)．
*/
bool  SafeOutputFile::close(void)
{
    if (fp==NULL) return false;

    bool ok = (fflush(fp)==0) && !ferror(fp);
#ifndef WIN32
    if (ok && keep_mode>=0) {
        if (fchmod(fileno(fp), (mode_t)keep_mode)!=0) ok = false;
    }
#endif
    if (SAFE_OUTPUT_TEST_FAIL(close)) ok = false;
    if (fclose(fp)!=0) ok = false;
    fp = NULL;
    closed = ok;
    return ok;
}


/*
新規のパスに置き換えずに確定する (link() が使えない場合)．既にパスがあれば EEXIST で失敗する．
Linux は renameat2(RENAME_NOREPLACE) (システムコール)．それ以外の POSIX では，置き換えないことが保証される方法が無いので失敗する
(存在の確認と rename() の組み合わせは，その間に他の出力が確定したファイルを上書きするので使わない)．
成功: 0，失敗: -1 (errno)．
*/
#ifndef WIN32
static int  _safe_output_rename_noreplace(const char* from, const char* to)
{
#ifdef JBXL_SAFE_OUTPUT_TEST_HOOKS
    if (safe_output_test_rename2_errno!=0) { errno = safe_output_test_rename2_errno; return -1;}
#endif
#if defined(__linux__) && defined(SYS_renameat2)
    return (int)syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, to, RENAME_NOREPLACE);
#else
    (void)from;
    (void)to;
    errno = ENOSYS;
    return -1;
#endif
}
#endif


/**
bool  SafeOutputFile::commit(void)

close() が成功した一時ファイルを出力するファイルに確定する．

- 既存のファイルを置き換える場合: POSIX は rename()，Windows は MoveFileExA(MOVEFILE_REPLACE_EXISTING)．
- 新規の場合: open() の後に他の出力が同じパスのファイルを作った (確定した) 場合は，それを置き換えずに失敗する (競合)．
  POSIX は link() (既にあれば失敗する) の後に一時ファイルの名前を消す．link() が使えないファイルシステムでは，Linux は
  renameat2(RENAME_NOREPLACE) で確定する．それも使えない場合 (古いカーネル，対応しないファイルシステム，Linux 以外) は，
  置き換えないことを保証できないので失敗する (そのようなファイルシステムには新規の出力ができない)．
  Windows は MoveFileExA() (MOVEFILE_REPLACE_EXISTING を付けないので置き換えない)．
- 確定の直前に，出力先が置き換えない種類 (ディレクトリ，FIFO 等) になっていた場合も失敗する．

失敗した場合は false (一時ファイルは discard() で削除される．出力先のファイルは削除も変更もしない)．
*/
bool  SafeOutputFile::commit(void)
{
    if (fp!=NULL) close();
    if (committed) return true;
    if (!closed || path==NULL || tmp_path==NULL) return false;
    if (SAFE_OUTPUT_TEST_FAIL(commit)) return false;

    int kind = _safe_output_target(path);
    if (kind<0) return false;
#ifdef JBXL_SAFE_OUTPUT_TEST_HOOKS
    if (safe_output_test_before_commit!=NULL) (*safe_output_test_before_commit)(path);  // 試験: 種類を調べた後の競合
#endif
    if (!replace || kind==0) {
        if (kind!=0) {
            PRINT_MESG("SafeOutputFile::commit: ERROR: %s was created by another output. not replaced.\n", path);
            errno = EEXIST;
            return false;
        }
#ifdef WIN32
        if (!MoveFileExA(tmp_path, path, MOVEFILE_WRITE_THROUGH)) return false;
#else
#ifdef JBXL_SAFE_OUTPUT_TEST_HOOKS
        int lrc;
        if (safe_output_test_link_errno!=0) {       // 試験: link() が使えないファイルシステムの模擬
            errno = safe_output_test_link_errno;
            lrc = -1;
        }
        else lrc = link(tmp_path, path);
#else
        int lrc = link(tmp_path, path);
#endif
        if (lrc==0) {
            if (remove(tmp_path)!=0) {
                PRINT_MESG("SafeOutputFile::commit: WARNING: failed to remove the temporary file %s\n", tmp_path);
            }
        }
        else {
            int err = errno;
            if (err==EEXIST) {
                PRINT_MESG("SafeOutputFile::commit: ERROR: %s was created by another output. not replaced.\n", path);
                errno = EEXIST;
                return false;
            }
            if (err!=EPERM && err!=ENOTSUP && err!=EOPNOTSUPP && err!=ENOSYS) return false;
            // link() が使えないファイルシステム: 置き換えない rename で確定する
            if (_safe_output_rename_noreplace(tmp_path, path)!=0) {
                int rerr = errno;
                if (rerr==EEXIST) {
                    PRINT_MESG("SafeOutputFile::commit: ERROR: %s was created by another output. not replaced.\n", path);
                }
                else if (rerr==EINVAL || rerr==ENOSYS || rerr==ENOTSUP || rerr==EOPNOTSUPP) {
                    PRINT_MESG("SafeOutputFile::commit: ERROR: the file system supports neither link() nor rename without replacement. %s is not created.\n", path);
                }
                errno = rerr;
                return false;
            }
        }
#endif
    }
    else {
#ifdef WIN32
        if (!MoveFileExA(tmp_path, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return false;
#else
        if (rename(tmp_path, path)!=0) return false;
#endif
    }
    ::free(tmp_path);
    tmp_path  = NULL;
    committed = true;
    return true;
}


/**
void  SafeOutputFile::discard(void)

確定していない一時ファイルを削除する．出力先のパスは削除しない (他の出力が確定したファイルを消さない)．
状態を初期化する（デストラクタでも呼ばれる）．
*/
void  SafeOutputFile::discard(void)
{
    if (fp!=NULL) {
        fclose(fp);
        fp = NULL;
    }
    if (tmp_path!=NULL) {
        if (remove(tmp_path)!=0) {
            PRINT_MESG("SafeOutputFile::discard: WARNING: failed to remove the incomplete file %s\n", tmp_path);
        }
        ::free(tmp_path);
    }
    if (path!=NULL) ::free(path);
    tmp_path  = NULL;
    path      = NULL;
    keep_mode = -1;
    replace   = false;
    closed    = false;
    committed = false;
}


#ifdef WIN32

/**
Windows用 ディスパッチャー

void  WinDisPatcher(int sno=0, unsigned int signal1, unsigned int signal2, ...);
  
  機能：シグナル（メッセージ）キューに溜まったシグナル（メッセージ）をディスパッチする．
        引数に，無視する（ディスパッチしない）シグナル（メッセージ）を複数（可変）個指定可能．
        プログラム自体を終了させるシグナル（メッセージ）がキューにあった場合は，プログラムを
        強制終了させる．Windowsの場合は WM_QUIT (0x0111)

        Windows 用のみ実装．Linux の処理の仕方は知らない.......（不勉強です）
  
  引数：無視するシグナル（メッセージ）の数，無視するシグナル１，無視するシグナル２，.........
        シグナル（メッセージ）自体は unsigned int で指定する．
        無視するシグナル（メッセージ）を指定しない場合は，引数無しで呼び出し可能
  
  例  ：DisPatcher(1, WM_NCLBUTTONDOWN);
        DisPatcher();    DisPatcher(0) と同じ  
*/
void  jbxl::DisPatcher(int signalno, ...)
{
    int   i;
    unsigned int*  ign_signal = NULL;

    va_list args;    
    va_start(args, signalno);

    if (signalno>0) {
        ign_signal = (unsigned int*)malloc(signalno*sizeof(int));
        if (ign_signal!=NULL) memset(ign_signal, 0, signalno*sizeof(int));
    }
    if (ign_signal==NULL) signalno = 0;
    for (i=0; i<signalno; i++) {
        ign_signal[i] = va_arg(args, unsigned int);
    }

    MSG msg;
    while (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)){
        TranslateMessage(&msg);
        if (msg.message==WM_QUIT) exit(1);            //    強制終了
        for (i=0; i<signalno; i++) { 
            if (msg.message==ign_signal[i]) {
                msg.message = WM_NULL;
                break;
            }
        }
        DispatchMessage(&msg);
    }

    free(ign_signal);
    va_end(args);
    return;
}

#endif
