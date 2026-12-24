#include "pk_menu_model.h"
#include <string.h>
static const char *names[] = {"Wi-Fi","Bluetooth","Infrared","USB","Media","Utilities","Games"};
static const struct { const char *id; int category; } mapping[] = {
    {"elf:wifianalyzer",0},{"elf:deauthdetect",0},{"elf:probesniffer",0},{"elf:rogueradar",0},{"MeowGotchi",0},{"PussySense",0},{"PussyFox",0},{"PussyWiFi",0},{"PussySnatcher",0},{"PussyInk",0},{"PussyPot",0},{"Capture",0},{"PussyLoot",5},
    {"Air Mouse",1},{"BLE Spam",1},{"elf:blespamdetect",1},{"elf:trackerdetect",1},
    {"Infrared",2},{"PussyIR",2},{"Bad USB",3},{"USB Dev",3},{"VU Meter",4},{"elf:meowplayer",4},{"lua:meowplayer",4},
    {"Matrix Rain",6}
};
const char *pk_category_name(int c) { return c >= 0 && c < PK_CATEGORY_COUNT ? names[c] : "Utilities"; }
int pk_category_for(const char *id) {
    if (id) for (unsigned i=0;i<sizeof(mapping)/sizeof(mapping[0]);++i)
        if (!strcmp(id,mapping[i].id)) return mapping[i].category;
    return 5;
}
int pk_menu_count(const pk_menu_t *m) {
    if (!m->inside) return PK_CATEGORY_COUNT;
    int n=0;for(int i=0;i<m->count;++i) if(pk_category_for(m->entries[i].id)==m->category) ++n;return n;
}
int pk_menu_entry_index(const pk_menu_t *m,int ordinal) {
    if(ordinal<0) return -1;
    for(int i=0;i<m->count;++i) if(pk_category_for(m->entries[i].id)==m->category && ordinal--==0) return i;
    return -1;
}
int pk_menu_focus(const pk_menu_t *m) { return m->inside ? m->focus[m->category] : m->category; }
static void remember(pk_menu_t *m) {
    int i=pk_menu_entry_index(m,m->focus[m->category]);
    if(i>=0) { memcpy(m->remembered[m->category],m->entries[i].id,40); }
    else m->remembered[m->category][0]=0;
}
void pk_menu_load(pk_menu_t *m,const AppMenuEntry_t *entries,int count) {
    m->count=0;m->pending[0]=0;
    if(entries) for(int i=0;i<count && i<PK_MENU_CAPACITY;++i) {
        if(!entries[i].id[0]) continue;
        AppMenuEntry_t e=entries[i];e.id[39]=0;e.name[63]=0;
        bool duplicate=false;for(int j=0;j<m->count;++j) if(!strcmp(e.id,m->entries[j].id)) duplicate=true;
        if(!duplicate) m->entries[m->count++]=e;
    }
    int oldcat=m->category;
    for(int c=0;c<PK_CATEGORY_COUNT;++c) {
        m->category=c;int n=0,found=-1;
        for(int i=0;i<m->count;++i) if(pk_category_for(m->entries[i].id)==c) {
            if(!strcmp(m->remembered[c],m->entries[i].id)) found=n;
            ++n;
        }
        if(found>=0) m->focus[c]=found;
        else if(m->focus[c]>=n) m->focus[c]=n ? n-1:0;
        remember(m);
    }
    m->category=oldcat;
}
void pk_menu_move(pk_menu_t *m,int delta) {
    if(m->pending[0]) return;
    int n=pk_menu_count(m);if(!n) return;
    int next=(pk_menu_focus(m)+delta)%n;if(next<0) next+=n;
    if(m->inside) {m->focus[m->category]=next;remember(m);} else m->category=next;
}
void pk_menu_activate(pk_menu_t *m,int ordinal) {
    if(m->pending[0] || ordinal<0 || ordinal>=pk_menu_count(m)) return;
    if(!m->inside) {m->category=ordinal;m->inside=true;return;}
    m->focus[m->category]=ordinal;remember(m);
    int i=pk_menu_entry_index(m,ordinal);if(i>=0) memcpy(m->pending,m->entries[i].id,40);
}
bool pk_menu_back(pk_menu_t *m) {
    if(m->pending[0]) return false;
    if(!m->inside) return true;
    m->inside=false;return false;
}
