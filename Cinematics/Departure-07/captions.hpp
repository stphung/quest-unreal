id<MTLDevice> gpu;
id<MTLTexture> tex(int w,int h,MTLPixelFormat fmt,MTLTextureUsage us){
 auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];d.usage=us;
 if(us&MTLTextureUsageRenderTarget)d.storageMode=MTLStorageModePrivate;
 return [gpu newTextureWithDescriptor:d];
}
id<MTLTexture> letters;
void title(){
 static int last=-2;int idx=-1;
 for(int i=0;i<12;i++){Cue s=cues[i];if(T>=s.start&&T<s.end){h.fx.x=S(s.start,s.start+.36,T)*S(s.end,s.end-.34,T);idx=i;}}
 if(idx==last)return; last=idx;
 int w=W,d=H/4;
 vector<unsigned char> alpha(w*d,0);
 if(idx>=0){
 auto ctx=CGBitmapContextCreate(alpha.data(),w,d,8,w,NULL,kCGImageAlphaOnly);
 CTFontRef font=CTFontCreateWithName(CFSTR("Baskerville"),W*.0238,NULL);
 NSAttributedString *a=[[NSAttributedString alloc] initWithString:[NSString stringWithUTF8String:cues[idx].line] attributes:@{(__bridge NSString *)kCTFontAttributeName:(__bridge id)font,(__bridge NSString*)kCTKernAttributeName:@(W*.00032)}];
 CTLineRef line=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)a);
 auto size=CTLineGetTypographicBounds(line,NULL,NULL,NULL);
 CGContextSetTextPosition(ctx,(w-size)*.5,d*.29); CTLineDraw(line,ctx);
 CFRelease(line);CFRelease(font);CGContextRelease(ctx);}
 [letters replaceRegion:MTLRegionMake2D(0,0,w,d) mipmapLevel:0 withBytes:alpha.data() bytesPerRow:w];
}
