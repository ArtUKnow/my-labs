#include <libxml/parser.h>
#include <libxml/tree.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
bool skip(const xmlNode *node){
    const char *name=(const char*)node->name;
    return !strcmp(name,"ref-list")||!strcmp(name,"references")||!strcmp(name,"script")||!strcmp(name,"style");
}
void write_text(xmlNode *node,FILE *out,bool &space){
    for(;node;node=node->next){
        if(node->type==XML_TEXT_NODE||node->type==XML_CDATA_SECTION_NODE){
            for(const unsigned char *p=node->content;p&&*p;++p){
                if(isspace(*p)){if(!space){fputc(' ',out);space=true;}}
                else{fputc(*p,out);space=false;}
            }
        }else if(node->type==XML_ELEMENT_NODE&&!skip(node)){
            if(!space){fputc(' ',out);space=true;}write_text(node->children,out,space);
            if(!space){fputc(' ',out);space=true;}
        }
    }
}
xmlNode *body_node(xmlNode *node){for(;node;node=node->next){if(node->type==XML_ELEMENT_NODE&&!strcmp((const char*)node->name,"body"))return node;xmlNode *found=body_node(node->children);if(found)return found;}return NULL;}
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"usage: extract_text INPUT.xml OUTPUT.txt\n");return 2;}
    xmlDoc *doc=xmlReadFile(argv[1],NULL,XML_PARSE_NONET);if(!doc)return 1;
    xmlNode *body=body_node(xmlDocGetRootElement(doc));if(!body){fprintf(stderr,"XML has no body element; extraction rejected\n");xmlFreeDoc(doc);return 1;}
    FILE *out=fopen(argv[2],"wb");if(!out){xmlFreeDoc(doc);return 1;}
    bool space=true;write_text(body->children,out,space);fputc('\n',out);bool good=!ferror(out);if(fclose(out))good=false;xmlFreeDoc(doc);return good?0:1;
}
