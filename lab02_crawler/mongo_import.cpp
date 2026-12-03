#include "crawler.h"
#include <mongoc/mongoc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <zlib.h>
#include "../lab01_corpus/table.h"
int ir_mongo_import_main(int argc,char **argv){
    if(argc!=4){fprintf(stderr,"usage: mongo-import DOCUMENTS_TSV MONGODB_URI DATABASE\n");return 2;}
    mongoc_init();mongoc_client_t *client=mongoc_client_new(argv[2]);if(!client)return 1;
    mongoc_collection_t *collection=mongoc_client_get_collection(client,argv[3],"articles");
    FILE *manifest=fopen(argv[1],"r");bool good=manifest!=NULL;unsigned count=0;
    corpus_table::Row row;if(good)good=row.read(manifest)&&row.count==5&&!strcmp(row.fields[0],"id");
    while(good&&row.read(manifest)){
        if(row.count!=5){good=false;break;}
        FILE *file=fopen(row.fields[1],"rb");if(!file){perror(row.fields[1]);good=false;break;}
        if(fseek(file,0,SEEK_END)){fclose(file);good=false;break;}long size=ftell(file);rewind(file);
        if(size<0||size>15*1024*1024){fclose(file);good=false;break;}
        uint8_t *data=(uint8_t*)malloc(size?size:1);good=data&&fread(data,1,size,file)==(size_t)size;fclose(file);
        if(!good){free(data);break;}
        bson_t filter=BSON_INITIALIZER,values=BSON_INITIALIZER,change=BSON_INITIALIZER,opts=BSON_INITIALIZER;
        BSON_APPEND_INT64(&filter,"_id",strtoll(row.fields[0],NULL,10));BSON_APPEND_UTF8(&values,"url",row.fields[2]);BSON_APPEND_UTF8(&values,"title",row.fields[3]);BSON_APPEND_UTF8(&values,"journal",row.fields[4]);
        BSON_APPEND_UTF8(&values,"content_kind","cleaned_article_text");BSON_APPEND_BINARY(&values,"text_gzip",BSON_SUBTYPE_BINARY,data,size);BSON_APPEND_INT64(&values,"stored_bytes",size);BSON_APPEND_DOCUMENT(&change,"$set",&values);BSON_APPEND_BOOL(&opts,"upsert",true);
        bson_error_t error={};good=mongoc_collection_update_one(collection,&filter,&change,&opts,NULL,&error);
        if(!good)fprintf(stderr,"MongoDB import: %s\n",error.message);
        bson_destroy(&filter);bson_destroy(&values);bson_destroy(&change);bson_destroy(&opts);free(data);if(good)++count;
        if(count&&count%5000==0)fprintf(stderr,"Imported %u articles\n",count);
    }
    if(manifest){if(ferror(manifest))good=false;fclose(manifest);}
    bson_t query=BSON_INITIALIZER;bson_error_t error={};int64_t stored=mongoc_collection_count_documents(collection,&query,NULL,NULL,NULL,&error);bson_destroy(&query);
    printf("processed: %u\nstored articles: %lld\ncollection: %s.articles\n",count,(long long)stored,argv[3]);
    if(stored<0){fprintf(stderr,"MongoDB count: %s\n",error.message);good=false;}
    mongoc_collection_destroy(collection);mongoc_client_destroy(client);return good?0:1;
}
