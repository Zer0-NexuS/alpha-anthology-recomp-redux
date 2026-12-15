// Shared scalar travel math for native adapters and generated GPU programs.
// All positions are pixels except scroll8/result, which retain eight fractional
// bits. Inputs here are the small original game-coordinate intervals.
ALPHA_WIDE_FN int alpha_wide_clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
ALPHA_WIDE_FN int alpha_wide_min(int a,int b){return a<b?a:b;}
ALPHA_WIDE_FN int alpha_wide_max(int a,int b){return a>b?a:b;}
ALPHA_WIDE_FN int alpha_wide_background_x(int scroll8,int screenx,int origin,int width,int left,int right,int lo,int hi){
 int travel=alpha_wide_min(hi-lo,alpha_wide_max(0,right-left-width));
 int target=(lo+hi)/2-origin-travel/2;
 if(right-left>=width)target=alpha_wide_clamp(target,left,right-width-travel);
 else target=(left+right-width)/2;
 int amount=alpha_wide_clamp(scroll8-lo*256,0,alpha_wide_max(0,(hi-lo)*256));
 int mapped=target*256+(hi>lo?amount*travel/(hi-lo):0);
 return alpha_wide_clamp(mapped+(screenx+origin)*256,left*256,right*256-1);
}
// The same normalized camera progress for the main view, with symmetric
// rounding retained by the existing MAX adapter.
ALPHA_WIDE_FN int alpha_wide_view_shift(int camera,int left,int right,int side){
 if(right-left<2*side||camera<left||camera>right)return 0;
 int span=right-left,numerator=(camera*2-left-right)*side;
 return numerator>=0?(numerator+span/2)/span:-((-numerator+span/2)/span);
}

