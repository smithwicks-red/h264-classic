/* mp4i_mactest MEDIA_DIR -- host test of MP4Import.c's Toolbox half against a
   MOCK Component Manager / File Manager / Movie Toolbox (behaviour as documented,
   not as measured: the VM test list is still the proof). Checks the one-file
   routing, capture in both registration orders, uncapture, delegation, refusals,
   the import arguments (atTime, addedDuration, usedTrack, outFlags), and that
   every Ptr/Handle is freed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define pascal
#include "../startup_stub/MacStub.h"
#include "../../codec-src/MP4Import.c"

/* ---- mock Component Manager ---- */
typedef struct ComponentRecord { ComponentDescription d; long refcon; int captured, registered; const char *name; struct ComponentRecord *orig; } CR;
struct ComponentInstanceRecord { CR *c; Handle storage; };
static CR gC[16]; static int gNC;
static struct ComponentInstanceRecord gI[64]; static int gNI;
static int gCodecCalls, gDelegated, gLivePtr;
static CR *CompOf(Component c) {   /* instances may be passed as components */
    int i; for (i = 0; i < gNI; i++) if ((void *)c == (void *)&gI[i]) return gI[i].c; return (CR *)c; }
OSErr GetComponentInfo(Component c, ComponentDescription *d, Handle a, Handle b, Handle e) {
    CR *r = CompOf(c); *d = r->d;
    if (a) { const char *n = r->name ? r->name : ""; size_t l = strlen(n); free(*a); *a = malloc(l + 1); (*a)[0] = (char)l; memcpy(*a + 1, n, l); ((long *)(a + 1))[0] = (long)l + 1; }
    return 0; }
Component FindNextComponent(Component prev, ComponentDescription *l) {
    int i = prev ? (int)((CR *)prev - gC) + 1 : 0;
    for (; i < gNC; i++) if (gC[i].registered && !gC[i].captured && gC[i].d.componentType == l->componentType &&
        (!l->componentSubType || gC[i].d.componentSubType == l->componentSubType) &&
        (!l->componentManufacturer || gC[i].d.componentManufacturer == l->componentManufacturer)) return (Component)&gC[i];
    return NULL; }
/* L1: CaptureComponent returns a NEW component id (IM: MoreToolbox), modelled as
   an unregistered slot that remembers the original */
Component CaptureComponent(Component c, Component by) { CR *n = &gC[gNC++]; *n = *(CR *)c; n->registered = 0; n->orig = (CR *)c; ((CR *)c)->captured = 1; return (Component)n; }
static int gAliasOK; static FSSpec gAliasTarget; static int gNeedNoUI;
OSErr UncaptureComponent(Component c) { CR *x = (CR *)c; (x->orig ? x->orig : x)->captured = 0; return 0; }
Component ResolveComponentAlias(Component c) { return NULL; }
long GetComponentRefcon(Component c) { return CompOf(c)->refcon; }
void SetComponentRefcon(Component c, long r) { CompOf(c)->refcon = r; }
void SetComponentInstanceStorage(ComponentInstance ci, Handle h) { ci->storage = h; }
ComponentInstance OpenComponent(Component c) { gI[gNI].c = (CR *)c; return &gI[gNI++]; }
OSErr CloseComponent(ComponentInstance ci) { return 0; }
ComponentResult DelegateComponentCall(ComponentParameters *p, ComponentInstance ci) { gDelegated++; return -8971; }
ComponentResult CallComponentCanDo(ComponentInstance ci, short s) { return 1; }
pascal ComponentResult H264CodecComponentDispatch(ComponentParameters *p, Handle s) { gCodecCalls++; return 0; }
/* ---- mock memory ---- */
Ptr NewPtr(Size n) { gLivePtr++; return malloc(n); }
Ptr NewPtrClear(Size n) { gLivePtr++; return calloc(1, n); }
void DisposePtr(Ptr p) { gLivePtr--; free(p); }
Handle NewHandle(Size n) { Handle h = malloc(sizeof(Ptr) + sizeof(long)); *h = malloc(n); ((long *)(h + 1))[0] = n; gLivePtr++; return h; }
Handle TempNewHandle(Size n, OSErr *e) { *e = 0; return NewHandle(n); }
void HLock(Handle h) {}
void DisposeHandle(Handle h) { free(*h); free(h); gLivePtr--; }
Size GetHandleSize(Handle h) { return ((long *)(h + 1))[0]; }
void BlockMoveData(const void *s, void *d, Size n) { memmove(d, s, n); }
/* ---- mock files: FSSpec name = host path ---- */
static FILE *gF[4];
OSErr FSpOpenDF(const FSSpec *s, char perm, short *rn) { FILE *f = fopen((const char *)s->name, "rb"); if (!f) return -43; gF[1] = f; *rn = 1; return 0; }
OSErr GetEOF(short rn, long *e) { long c = ftell(gF[rn]); fseek(gF[rn], 0, SEEK_END); *e = ftell(gF[rn]); fseek(gF[rn], c, SEEK_SET); return 0; }
OSErr SetFPos(short rn, short m, long o) { return fseek(gF[rn], o, SEEK_SET) ? -40 : 0; }
OSErr FSRead(short rn, long *n, void *b) { *n = (long)fread(b, 1, *n, gF[rn]); return 0; }
OSErr FSClose(short rn) { fclose(gF[rn]); return 0; }
OSErr NewAliasMinimal(const FSSpec *s, AliasHandle *a) { Handle h = NewHandle(150); memset(*h, 0xA1, 150); *a = (AliasHandle)h; return 0; }
OSErr ResolveAlias(const FSSpec *f, AliasHandle a, FSSpec *s, Boolean *c) { printf("FAIL ResolveAlias (may show UI) called\n"); return -43; }
OSErr ResolveAliasWithMountFlags(const FSSpec *f, AliasHandle a, FSSpec *s, Boolean *c, unsigned long fl) {
    if (!(fl & kResolveAliasFileNoUI)) gNeedNoUI++;
    if (!gAliasOK) return -43;
    *s = gAliasTarget; *c = 0; return 0; }
/* ---- mock movies ---- */
struct MovieRecord { long dur, scale, tracks; }; static struct MovieRecord gSrc, gDst; static int gMoviesLive;
static long gLastAt, gHandleOK;
OSErr NewMovieFromHandle(Movie *m, Handle h, short fl, Boolean *c) {
    int kind; long d = -1; unsigned long n = (unsigned long)GetHandleSize(h); unsigned char *b = (unsigned char *)*h; unsigned long i;
    gHandleOK = MP4I_Classify(b, n, &kind) == 0 && kind == MP4I_KIND_AVC;
    for (i = 4; i + 4 < n; i++) if (!memcmp(b + i, "alis", 4) && b[i + 4] == 0 && b[i + 7] == 0 && b[i + 8] == 0xA1 && b[i + 8 + 149] == 0xA1) { d = i; break; }
    if (d < 0) gHandleOK = 0;
    gSrc.dur = 5000; gSrc.scale = 1000; gSrc.tracks = 2; *m = &gSrc; gMoviesLive++; return 0; }
OSErr InsertMovieSegment(Movie s, Movie d, TimeValue a, TimeValue dur, TimeValue at) { gLastAt = at; d->tracks += s->tracks; d->dur += (dur * d->scale + s->scale / 2) / s->scale; return 0; }
OSErr AddMovieSelection(Movie d, Movie s) { d->tracks += s->tracks; return 0; }
void GetMovieSelection(Movie m, TimeValue *a, TimeValue *b) { *a = *b = 0; }
void SetMovieSelection(Movie m, TimeValue a, TimeValue b) { gLastAt = a; }
TimeValue GetMovieDuration(Movie m) { return m->dur; } TimeScale GetMovieTimeScale(Movie m) { return m->scale; }
long GetMovieTrackCount(Movie m) { return m->tracks; } Track GetMovieIndTrack(Movie m, long i) { return (Track)(long)(i * 16); }
void DisposeMovie(Movie m) { gMoviesLive--; } OSErr GetMoviesError(void) { return 0; }
void ConvertTimeScale(TimeRecord *t, TimeScale s) { t->value.lo = t->value.lo * s / t->scale; t->scale = s; }

static int gFail;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL %s\n", msg); gFail++; } else printf("ok   %s\n", msg); } while (0)
static ComponentResult Call(short what, ComponentInstance ci, int np, long *args) {
    ComponentParameters *p = calloc(1, sizeof(ComponentParameters) + sizeof(long) * (np ? np : 1)); ComponentResult r; int i;
    p->what = what; p->paramSize = (UInt8)(4 * np); for (i = 0; i < np; i++) p->params[i] = args[np - 1 - i];
    r = H264OneFileDispatch(p, ci ? ci->storage : NULL); free(p); return r; }
static ComponentInstance Open(CR *c) { ComponentInstance ci = OpenComponent((Component)c); long a = (long)ci; Call(-1, ci, 1, &a); return ci; }
static long Import(ComponentInstance ci, const char *dir, const char *file, long inFlags, long *out, Track *used, TimeValue *added) {
    static FSSpec s; long a[8];
    sprintf((char *)s.name, "%s/%s", dir, file);
    gDst.dur = 0; gDst.scale = 600; gDst.tracks = 1;
    a[0] = (long)&s; a[1] = (long)&gDst; a[2] = 0; a[3] = (long)used; a[4] = 1200; a[5] = (long)added; a[6] = inFlags; a[7] = (long)out;
    return Call(kMP4I_SelImportFile, ci, 8, a); }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "media";
    CR *appleMpg4 = &gC[0], *ours = &gC[1], *codec = &gC[2], *ours4v = &gC[3];
    ComponentInstance ci, cc; long out; Track used; TimeValue added; long r, a;
    gNC = 5;
    appleMpg4->d.componentType = kMP4IComponentType; appleMpg4->d.componentSubType = kMP4ISubMPG4; appleMpg4->d.componentManufacturer = 0x6170706CUL;
    ours->d = appleMpg4->d; ours->d.componentManufacturer = kMP4IManufacturer;
    appleMpg4->name = "MPEG-4 Importer"; ours->name = "MPEG-4 (H.264) Importer";
    gC[4].d = appleMpg4->d; gC[4].d.componentManufacturer = 0x58585858UL; gC[4].name = "Other MP4 Importer"; gC[4].registered = 1; /* L3 decoy */
    ours4v->d = ours->d; ours4v->d.componentSubType = kMP4ISubM4V;
    codec->d.componentType = 0x696D6463UL; codec->d.componentSubType = 0x61766331UL; codec->d.componentManufacturer = kMP4IManufacturer;
    codec->registered = ours->registered = ours4v->registered = 1;
    /* order B: ours registers first, Apple's absent */
    ci = Open(ours); r = Call(kMP4I_Register, ci, 0, NULL); Call(-2, ci, 0, NULL);
    CHECK(r == 0 && ours->refcon == 0, "order B: Register with Apple's absent -> registered, nothing captured");
    appleMpg4->registered = 1;                    /* Apple's registers later */
    ci = Open(ours);
    CHECK(!gC[4].captured, "L3: a third-party 'eat ' 'mpg4' (not named MPEG-4 Importer) is never captured");
    CHECK(appleMpg4->captured && ours->refcon != 0 && ours->refcon != (long)appleMpg4 && OpenComponent((Component)ours->refcon) != NULL,
          "order B: first Open captures Apple's late; refcon = new id, OpenComponent(refcon) works");
    CHECK(((unsigned long)ci->storage & 1) == 1, "importer storage is tagged (odd)");
    { ComponentDescription l = appleMpg4->d; l.componentManufacturer = 0;
      CHECK(FindNextComponent(NULL, &l) == (Component)ours, "lookup for 'eat '/'mpg4' now finds ours first"); }
    r = Call(kMP4I_Unregister, ci, 0, NULL); Call(-2, ci, 0, NULL);
    CHECK(!appleMpg4->captured && ours->refcon == 0, "Unregister releases Apple's");
    /* order A: Apple's present at Register */
    ci = Open(ours); Call(kMP4I_Register, ci, 0, NULL);
    CHECK(appleMpg4->captured, "order A: Register captures");
    Call(-2, ci, 0, NULL);
    r = Call(kMP4I_Unregister, NULL, 0, NULL);
    CHECK(r == 0 && !appleMpg4->captured && ours->refcon == 0 && gCodecCalls == 0, "M3: Unregister with no instance releases the capture (decoder not called)");
    r = Call(kMP4I_Register, NULL, 0, NULL);
    CHECK(r == 0 && appleMpg4->captured && ours->refcon != 0 && gCodecCalls == 0, "M3: Register with no instance captures (decoder not called)");
    ci = Open(ours);
    /* routing: the decoder */
    gCodecCalls = 0; cc = OpenComponent((Component)codec); a = (long)cc; Call(-1, cc, 1, &a);
    cc->storage = (Handle)malloc(64); Call(6, cc, 0, NULL); Call(-2, cc, 0, NULL); free(cc->storage);
    CHECK(gCodecCalls == 3, "decoder Open/call/Close all go to H264CodecComponentDispatch");
    gCodecCalls = 0;
    /* imports */
    { static const char *const avc[] = { "base_noaudio.mp4", "main_aac.mp4", "high_pyr.mp4", "p1_high_bf.mp4", "edit_trim.mp4",
                                         "co64_high_pyr.mp4", "moovend_main_aac.mp4", "main_bf_faststart.mp4", 0 }; int i;
      for (i = 0; avc[i]; i++) {
        char m[160]; gHandleOK = 0; used = NULL; added = -1; out = -1; gDelegated = 0;
        r = Import(ci, dir, avc[i], 0, &out, &used, &added);
        sprintf(m, "%s: ours, err %ld, handle moov ok %ld, at %ld, added %ld (600ths), usedTrack %ld, outFlags %ld",
                avc[i], r, gHandleOK, gLastAt, (long)added, (long)used, out);
        CHECK(r == 0 && gHandleOK && gLastAt == 1200 && added == 3000 && used == (Track)32 && out == (kMP4I_ResultComplete | kMP4I_ResultMultipleTracks) && !gDelegated, m);
      } }
    gDelegated = 0; r = Import(ci, dir, "mp4v_aac.mp4", 0, &out, &used, &added);
    CHECK(gDelegated == 1 && r == -8971, "mp4v_aac.mp4 delegated to Apple's importer");
    gDelegated = 0; r = Import(ci, dir, "audio_only.m4a", 0, &out, &used, &added);
    CHECK(gDelegated == 1, "audio_only.m4a delegated");
    gDelegated = 0; r = Import(ci, dir, "frag.mp4", 0, &out, &used, &added);
    CHECK(r == kMP4I_ErrFragmented && !gDelegated, "frag.mp4 refused -2048, no delegation");
    r = Import(ci, dir, "trunc_moov.mp4", 0, &out, &used, &added);
    CHECK(r == kMP4I_ErrMalformed, "trunc_moov.mp4 refused -2002");
    r = Import(ci, dir, "main_aac.mp4", kMP4I_MustUseTrack, &out, &used, &added);
    CHECK(r == kMP4I_ErrParam, "movieImportMustUseTrack refused -50");
    r = Import(ci, dir, "main_aac.mp4", kMP4I_InParallel, &out, &used, &added);
    CHECK(r == 0 && gLastAt == 0, "movieImportInParallel: AddMovieSelection at atTime, selection restored");
    { long v[3]; static FSSpec s; unsigned char valid = 0; sprintf((char *)s.name, "%s/high_pyr.mp4", dir);
      v[0] = (long)&s; v[1] = 0; v[2] = (long)&valid; r = Call(kMP4I_SelValidate, ci, 3, v);
      CHECK(r == 0 && valid == kMP4I_Valid, "MovieImportValidate on an avc1 file -> 128"); }
    gDelegated = 0; { long v[1]; OSType t; v[0] = (long)&t; Call(kMP4I_SelGetFileType, ci, 1, v); }
    CHECK(gDelegated == 1, "GetFileType delegated");
    { long s = 0; *(short *)&s = kMP4I_SelImportFile; r = Call(kMP4I_CanDo, ci, 1, &s); }   /* the short is the first 2 bytes of the parameter area */
    CHECK(r == 1, "CanDo(MovieImportFile) = 1 (short read from the first 2 bytes of params)");
    CHECK(gCodecCalls == 0, "no importer call reached the decoder");
    Call(kMP4I_Unregister, ci, 0, NULL); Call(-2, ci, 0, NULL);
    /* M4V twin: no Apple twin of its own -> delegates through our mpg4 (Apple's captured & hidden) */
    ci = Open(ours); Call(kMP4I_Register, ci, 0, NULL);
    { ComponentInstance c4 = Open(ours4v); gDelegated = 0; Import(c4, dir, "mp4v_aac.mp4", 0, &out, &used, &added);
      CHECK(gDelegated == 1 && gI[gNI - 1].c == ours, "'M4V ' twin delegates non-avc1 to our 'mpg4' (which owns Apple's)"); Call(-2, c4, 0, NULL); }
    Call(kMP4I_Unregister, ci, 0, NULL); Call(-2, ci, 0, NULL);
    /* M2: MovieImportDataRef end to end: alias resolved without UI, dref from NewAliasMinimal */
    ci = Open(ours); Call(kMP4I_Register, ci, 0, NULL);
    { long a9[9]; Handle ah = NewHandle(300); memset(*ah, 0xB2, 300);
      sprintf((char *)gAliasTarget.name, "%s/main_aac.mp4", dir); gAliasOK = 1; gHandleOK = 0;
      gDst.dur = 0; gDst.scale = 600; gDst.tracks = 1; out = 0; used = NULL; added = -1; gDelegated = 0;
      a9[0] = (long)ah; a9[1] = (long)rAliasType; a9[2] = (long)&gDst; a9[3] = 0; a9[4] = (long)&used; a9[5] = 600; a9[6] = (long)&added; a9[7] = 0; a9[8] = (long)&out;
      r = Call(kMP4I_SelImportDataRef, ci, 9, a9);
      CHECK(r == 0 && gHandleOK && gLastAt == 600 && added == 3000 && out == 72 && !gDelegated && gNeedNoUI == 0,
            "M1/M2: MovieImportDataRef: no-UI resolve, dref = NewAliasMinimal (not caller's alias), at 600, added 3000");
      gAliasOK = 0; gDelegated = 0; r = Call(kMP4I_SelImportDataRef, ci, 9, a9);
      CHECK(gDelegated == 1, "unresolvable alias data ref -> delegated");
      DisposeHandle(ah); }
    Call(kMP4I_Unregister, ci, 0, NULL); Call(-2, ci, 0, NULL);
    CHECK(gLivePtr == 0 && gMoviesLive == 0, "every Ptr/Handle/Movie disposed");
    printf("mp4i_mactest: %s (%d failures)\n", gFail ? "FAIL" : "PASS", gFail);
    return gFail != 0;
}
