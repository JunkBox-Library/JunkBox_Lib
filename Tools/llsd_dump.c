/**
@brief    LLMesh データのヘッダ，頂点，インデックス，法線，UV，スキンの重みを表示するツール
@file     llsd_dump.c
*/

/**
llmesh データ処理用

*/

#include <limits.h>

#include "common.h"
#include "tools.h"
#include "llsd_tool.h"
#include "gz_tool.h"


int main(int argc, char** argv)
{
    //DebugMode = ON;

    long   sz;
    unsigned char*  buf;
    char*  key = NULL;
    FILE*  fp;

    if (argc<2) {
        fprintf(stderr,"Usage %s llmesh_file [key]\n", argv[0]);
        exit(1);
    }
    if (argc==3) key = argv[2];

    sz = file_size(argv[1]);
    if (sz<=0) {
        fprintf(stderr, "Cannot get file size: %s\n", argv[1]);
        exit(1);
    }
    if (sz>INT_MAX) {   // LLSD の関数はサイズを int で受け取る
        fprintf(stderr, "File is too large: %s\n", argv[1]);
        exit(1);
    }
    buf = (unsigned char*)malloc(sz);
    if (buf==NULL) {
        fprintf(stderr, "No more memory!\n");
        exit(1);
    }
    fp = fopen(argv[1], "rb");
    if (fp==NULL) {
        fprintf(stderr, "Cannot open file: %s\n", argv[1]);
        free(buf);
        exit(1);
    }
    size_t ret = fread(buf, (size_t)sz, 1, fp);
    fclose(fp);
    if (ret!=1) {
        fprintf(stderr, "Cannot read file: %s\n", argv[1]);
        free(buf);
        exit(1);
    }

    ////////////////////////////////////////////////
    tXML* xml = NULL; 
    int hdsz  = llsd_bin_get_length(buf, (int)sz);
    xml = llsd_bin_parse(buf, hdsz); 
    if (xml!=NULL) {
        fprintf(stdout, "=== Header (%d Byte) =========\n", hdsz);
        print_xml(stdout, xml, 2);
        del_xml(&xml);
    }

    // LOD
    tXML* lod = llsd_bin_get_block_data(buf, (int)sz, "high_lod");
    if (lod==NULL) lod = llsd_bin_get_block_data(buf, (int)sz, "medium_lod");
    if (lod==NULL) lod = llsd_bin_get_block_data(buf, (int)sz, "low_lod");
    if (lod==NULL) {
        fprintf(stderr, "No LOD data\n");
        free(buf);
        exit(1);
    }


    fprintf(stdout, "\n=== LOD =========\n");
    print_tTree_tree(stdout, lod, "  ");

    int n = 0;

    // INDEX
    tList* lpindex = get_xml_content_list_bystr(lod, "<map><key>TriangleList</key><binary>");
    tList* index = lpindex;
    fprintf(stdout, "\n== INDEXES =========\n");
    n = 0;
    while (index!=NULL) {
        if (index->altp!=NULL) {
            //fprintf(stdout, "%s\n", index->altp->ldat.key.buf);
            Buffer idx = decode_base64_Buffer(index->altp->ldat.key);
            fprintf(stdout, "====== INDEX (%d, %d) =========\n", n, idx.vldsz/2);
            if (n==0) {  // n>0 は省略
                uWord* dat = (uWord*)idx.buf;
                int i;
                for (i=0; i<idx.vldsz/2; i++) fprintf(stdout, "%d ", dat[i]);
                fprintf(stdout, "\n");
            }
            free_Buffer(&idx);
        }
        index = index->next;
        n++;
    }
    del_tList(&lpindex);

    // POSITION & WEIGHT
    tList* lppostn = get_xml_content_list_bystr(lod, "<map><key>Position</key><binary>");
    tList* lpweght = get_xml_content_list_bystr(lod, "<map><key>Weights</key><binary>");
    tList* postn = lppostn;
    tList* weght = lpweght;
    //
    fprintf(stdout, "\n== POSITION & WEIGHT =========\n");
    n = 0;
    while (postn!=NULL) {
        int vertex_num = 0;
        int joints_num = 0;
        // POSITION
        if (postn->altp!=NULL) {
            //fprintf(stdout, "%s\n", postn->altp->ldat.key.buf);
            Buffer pos = decode_base64_Buffer(postn->altp->ldat.key);
            fprintf(stdout, "====== POSITION (%d, %d) =========\n", n, pos.vldsz/2);
            if (n==0) {  // n>0 は省略
                uWord* dat = (uWord*)pos.buf;
                int i;
                for (i=0; i<pos.vldsz/2; i++) fprintf(stdout, "%d ", dat[i]);
                fprintf(stdout, "\n");
            }
            vertex_num = pos.vldsz/6;
            free_Buffer(&pos);
        }

        // WEIGHT
        if (vertex_num>0 && weght!=NULL && weght->altp!=NULL) {
            //fprintf(stdout, "%s\n", weght->altp->ldat.key.buf);
            Buffer wgt = decode_base64_Buffer(weght->altp->ldat.key);
            uWord* weight = llsd_bin_get_skin_weight((uByte*)wgt.buf, wgt.vldsz, vertex_num, &joints_num);

            fprintf(stdout, "====== WEIGHT (%d) =========\n", n);
            if (n==0 && weight!=NULL) {  // n>0 は省略
                int i, j;
                for (i=0; i<vertex_num; i++) {
                    for (j=0; j<joints_num; j++) {
                        int pos = i*joints_num + j;
                        if (weight[pos]!=0) fprintf(stdout, "[%d,%2d = %d] ", i, j, weight[pos]);
                        //if (weight[pos]!=0) fprintf(stdout, "[%d,%2d] ", i, j);
                    }
                    fprintf(stdout, "\n");
                }
                fprintf(stdout, "\n");
            }
            free_Buffer(&wgt);
            freeNull(weight);
            weght = weght->next;
        }
        postn = postn->next;
        n++;
    }
    del_tList(&lppostn);
    del_tList(&lpweght);

    // NORMAL
    tList* lpnrmal = get_xml_content_list_bystr(lod, "<map><key>Normal</key><binary>");
    tList* nrmal = lpnrmal;
    fprintf(stdout, "\n== NORMAL =========\n");
    n = 0;
    while (nrmal!=NULL) {
        if (nrmal->altp!=NULL) {
            //fprintf(stdout, "%s\n", nrmal->altp->ldat.key.buf);
            Buffer nml = decode_base64_Buffer(nrmal->altp->ldat.key);
            fprintf(stdout, "====== NORMAL (%d, %d) =========\n", n, nml.vldsz/2);
            if (n==0) {  // n>0 は省略
                uWord* dat = (uWord*)nml.buf;
                int i;
                for (i=0; i<nml.vldsz/2; i++) fprintf(stdout, "%d ", dat[i]);
                fprintf(stdout, "\n");
            }
            free_Buffer(&nml);
        }
        nrmal = nrmal->next;
        n++;
    }
    del_tList(&lpnrmal);

    // UVMAP
    tList* lpuvmap = get_xml_content_list_bystr(lod, "<map><key>TexCoord0</key><binary>");
    tList* uvmap = lpuvmap;
    fprintf(stdout, "\n== UVMAP =========\n");
    n = 0;
    while (uvmap!=NULL) {
        if (uvmap->altp!=NULL) {
            //fprintf(stdout, "%s\n", uvmap->altp->ldat.key.buf);
            Buffer uvm = decode_base64_Buffer(uvmap->altp->ldat.key);
            fprintf(stdout, "====== UVMAP (%d, %d) =========\n", n, uvm.vldsz/2);
            if (n==0) {  // n>0 は省略
                uWord* dat = (uWord*)uvm.buf;
                int i;
                for (i=0; i<uvm.vldsz/2; i++) fprintf(stdout, "%d ", dat[i]);
                fprintf(stdout, "\n");
            }
            free_Buffer(&uvm);
        }
        uvmap = uvmap->next;
        n++;
    }
    del_tList(&lpuvmap);

    del_xml(&lod);


    ///////////////////////////////////////////////////////////////////
    if (key!=NULL) {
        fprintf(stdout, "\n== %s BLOCK =========\n", key);
        xml= llsd_bin_get_block_data(buf, (int)sz, key);
        if (xml!=NULL) {
            fprintf(stdout, "\n");
            print_xml(stdout, xml, 2);
        }
    }
    del_xml(&xml);

    free(buf);
    return 0;
}

