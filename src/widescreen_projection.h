#pragma once
#include <stdint.h>
// Project the same effective main camera through an authored parallax ratio.
// side + viewShift is the camera displacement from the original 4:3 view.
// Fitting every plane independently to the full width can strand finite art
// outside the opening in the foreground that is supposed to reveal it.
static inline int alpha_wide_projected_shift(int viewShift,int nativeProgress,int side,int numerator,int denominator){
    if(denominator<=0)return 0;
    const int viewProgress=nativeProgress-viewShift-side;
    // Project both integer camera positions, rather than rounding their
    // difference. This preserves the original parallax phase and avoids a
    // one-pixel reversal when the native and adapted steps round differently.
    return nativeProgress*numerator/denominator-side-viewProgress*numerator/denominator;
}
// Keep a finite native plane inside its original painted pixel range. Start
// from the same projected camera, then distribute any necessary reduction
// over its WHOLE travel; there is no extra corner-only movement or resampling.
// Unconstrained planes retain their exact original integer parallax phase.
static inline int alpha_wide_fit_projected_shift(int viewShift,int nativeProgress,int side,int numerator,int denominator,
                                               int fromProgress,int toProgress,int artFirst,int artLast,int viewportWidth){
    const int projected=alpha_wide_projected_shift(viewShift,nativeProgress,side,numerator,denominator);
    if(denominator<=0||numerator<=0||artLast-artFirst<viewportWidth)return projected;
    const int native=nativeProgress*numerator/denominator;
    const int wanted=native-projected;
    const int wantedFrom=side+(fromProgress-side)*numerator/denominator;
    const int wantedTo=side+(toProgress-side)*numerator/denominator;
    if(wantedTo<=wantedFrom)return projected;
    const int lastOrigin=artLast-viewportWidth;
    const int first=wantedFrom<artFirst?artFirst:wantedFrom>lastOrigin?lastOrigin:wantedFrom;
    const int last=wantedTo<artFirst?artFirst:wantedTo>lastOrigin?lastOrigin:wantedTo;
    if(first==wantedFrom&&last==wantedTo)return projected;
    int progress=wanted-wantedFrom;
    if(progress<0)progress=0;
    if(progress>wantedTo-wantedFrom)progress=wantedTo-wantedFrom;
    const int position=first+(int)((int64_t)(last-first)*progress/(wantedTo-wantedFrom));
    return native-position;
}
