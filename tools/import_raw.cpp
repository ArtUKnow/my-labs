#include <mongoc/mongoc.h>
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/sha.h>
#endif
bool verify(const void *data,int size,long long expected,const char *hash){
    z_stream stream={};if(inflateInit2(&stream,31)!=Z_OK)return false;stream.next_in=(Bytef*)data;stream.avail_in=size;
#ifdef __APPLE__
    CC_SHA256_CTX state;CC_SHA256_Init(&state);
#else
    SHA256_CTX state;SHA256_Init(&state);
#endif
    unsigned char block[65536],digest[32];int status=Z_OK;long long bytes=0;
    while(status==Z_OK){stream.next_out=block;stream.avail_out=sizeof block;status=inflate(&stream,Z_NO_FLUSH);size_t n=sizeof block-stream.avail_out;bytes+=n;
#ifdef __APPLE__
        CC_SHA256_Update(&state,block,(CC_LONG)n);
#else
        SHA256_Update(&state,block,n);
#endif
    }
    inflateEnd(&stream);
#ifdef __APPLE__
    CC_SHA256_Final(digest,&state);
#else
    SHA256_Final(digest,&state);
#endif
    char actual[65];for(int i=0;i<32;++i)snprintf(actual+2*i,3,"%02x",digest[i]);return status==Z_STREAM_END&&bytes==expected&&!strcmp(actual,hash);
}
int main(int argc,char **argv){
    if(argc!=4){fprintf(stderr,"usage: import_raw ARCHIVE.sqlite MONGODB_URI DATABASE\n");return 2;}
    sqlite3 *source=NULL;if(sqlite3_open_v2(argv[1],&source,SQLITE_OPEN_READONLY,NULL)!=SQLITE_OK)return 1;
    sqlite3_stmt *rows=NULL;const char *sql="SELECT url,record_id,record_url,source,source_format,content_type,raw_gzip,raw_bytes,sha256,crawled_at,checked_at,etag,last_modified FROM raw_documents ORDER BY url";
    if(sqlite3_prepare_v2(source,sql,-1,&rows,NULL)!=SQLITE_OK){fprintf(stderr,"%s\n",sqlite3_errmsg(source));return 1;}
    mongoc_init();mongoc_client_t *client=mongoc_client_new(argv[2]);if(!client)return 1;mongoc_collection_t *target=mongoc_client_get_collection(client,argv[3],"raw_documents");
    unsigned count=0;int status;bool good=true;const char *keys[]={"url","record_id","record_url","source","source_format","content_type","raw_gzip","raw_bytes","sha256","crawled_at","checked_at","etag","last_modified"};
    while((status=sqlite3_step(rows))==SQLITE_ROW){
        const void *data=sqlite3_column_blob(rows,6);int n=sqlite3_column_bytes(rows,6);const char *hash=(const char*)sqlite3_column_text(rows,8);
        if(n>15*1024*1024||!verify(data,n,sqlite3_column_int64(rows,7),hash)){fprintf(stderr,"Invalid or unsupported body: %s\n",sqlite3_column_text(rows,0));good=false;break;}
        bson_t filter=BSON_INITIALIZER,values=BSON_INITIALIZER,change=BSON_INITIALIZER,opts=BSON_INITIALIZER;
        BSON_APPEND_UTF8(&filter,"_id",(const char*)sqlite3_column_text(rows,0));
        for(int col=0;col<13;++col){if(col==6)BSON_APPEND_BINARY(&values,keys[col],BSON_SUBTYPE_BINARY,(const uint8_t*)data,n);else if(col==7||col==9||col==10)BSON_APPEND_INT64(&values,keys[col],sqlite3_column_int64(rows,col));else{const char *text=(const char*)sqlite3_column_text(rows,col);BSON_APPEND_UTF8(&values,keys[col],text?text:"");}}
        BSON_APPEND_DOCUMENT(&change,"$set",&values);BSON_APPEND_BOOL(&opts,"upsert",true);bson_error_t error={};good=mongoc_collection_update_one(target,&filter,&change,&opts,NULL,&error);
        bson_destroy(&filter);bson_destroy(&values);bson_destroy(&change);bson_destroy(&opts);if(!good){fprintf(stderr,"%s\n",error.message);break;}++count;if(count%5000==0)fprintf(stderr,"Verified and imported %u raw resources\n",count);
    }
    good=good&&status==SQLITE_DONE;printf("verified_imported_resources: %u\n",count);sqlite3_finalize(rows);sqlite3_close(source);mongoc_collection_destroy(target);mongoc_client_destroy(client);return good?0:1;
}
