// Letters come from a font in this repository, so every computer draws the same
// captions. Coverage goes to the shader, which adds the shadow and the fade.
#include "draw.hpp"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "type/stb_truetype.h"
#pragma clang diagnostic pop

struct Lettering {
 vector<unsigned char> file;stbtt_fontinfo font;
 Lettering(){
  ifstream in("type/LibreBaskerville.ttf",ios::binary);
  file.assign(istreambuf_iterator<char>(in),{});
  if(file.empty()||!stbtt_InitFont(&font,file.data(),0)){fprintf(stderr,"The caption font is missing.\n");exit(3);}
 }
 // Draw the line, or only measure it when there is nowhere to draw. Returns its width.
 float set(const char *text,float size,float spacing,float x,float baseline,uint8_t *alpha,int w,int d)const{
  const float scale=stbtt_ScaleForMappingEmToPixels(&font,size),start=x;
  for(const char *c=text;*c;c++){
   const int glyph=stbtt_FindGlyphIndex(&font,(unsigned char)*c);
   if(!glyph || (unsigned char)*c>126){fprintf(stderr,"The caption font has no letter for: %s\n",text);exit(3);}
   int advance,bearing;stbtt_GetGlyphHMetrics(&font,glyph,&advance,&bearing);
   if(alpha){
    const float fx=x-floorf(x),fy=baseline-floorf(baseline);int x0,y0,x1,y1;
    stbtt_GetGlyphBitmapBoxSubpixel(&font,glyph,scale,scale,fx,fy,&x0,&y0,&x1,&y1);
    const int gw=x1-x0,gh=y1-y0;vector<uint8_t> ink(size_t(gw)*gh);
    if(gw&&gh)stbtt_MakeGlyphBitmapSubpixel(&font,ink.data(),gw,gh,gw,scale,scale,fx,fy,glyph);
    for(int j=0;j<gh;j++)for(int i=0;i<gw;i++){
     const int px=int(floorf(x))+x0+i,py=int(floorf(baseline))+y0+j;
     if(px>=0&&px<w&&py>=0&&py<d)alpha[size_t(py)*w+px]=max(alpha[size_t(py)*w+px],ink[size_t(j)*gw+i]);
    }
   }
   x+=advance*scale+spacing;
   if(c[1])x+=stbtt_GetGlyphKernAdvance(&font,glyph,stbtt_FindGlyphIndex(&font,(unsigned char)c[1]))*scale;
  }
  return x-start;
 }
};
void title(){
 static int last=-2;int idx=-1;
 for(int i=0;i<12;i++){Cue s=cues[i];if(T>=s.start&&T<s.end){h.fx.x=S(s.start,s.start+.36,T)*S(s.end,s.end-.34,T);idx=i;}}
 if(idx==last)return; last=idx;
 static const Lettering letters;
 // This font is drawn larger than the Baskerville of the first cut. The size gives each line the same length.
 const int w=W,d=H/4;const float size=W*.0188f,spacing=W*.00032f;
 vector<uint8_t> alpha(size_t(w)*d,0);
 if(idx>=0){
  const char *text=cues[idx].line;
  const float width=letters.set(text,size,spacing,0,0,nullptr,0,0);
  letters.set(text,size,spacing,(w-width)*.5f,d*.71f,alpha.data(),w,d);
 }
 draw::caption(alpha.data());
}
