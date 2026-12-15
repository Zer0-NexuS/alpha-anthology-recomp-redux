// Independent finite bands only. Original rigid terrain registration is preserved.
#pragma once
#include <stdint.h>
typedef struct alpha_saturn_background_profile {uint32_t code;unsigned layer,left,right,lo,hi,camera_inset;} alpha_saturn_background_profile;
static const alpha_saturn_background_profile alpha_saturn_background_profiles[]={
{0xc13d5745u,1,304,960,386,542,64}, /* STG00 NBG1 */
{0xc13d5745u,2,8,512,53,106,64}, /* STG00 NBG2 */
{0x613fa904u,1,314,1000,358,569,64}, /* STG01 NBG1 */
{0x543fd016u,2,32,512,54,105,64}, /* STG02 NBG2 */
{0x71d9ce8fu,1,377,975,377,550,64}, /* STG03 NBG1 */
{0x71d9ce8fu,2,332,948,388,540,64}, /* STG03 NBG2 */
{0x2e7bc09du,2,352,928,407,519,64}, /* STG04 NBG2 */
{0x1da530b5u,1,352,1024,352,576,64}, /* STG05 NBG1 */
{0x0bb64f29u,2,256,928,352,576,64}, /* STG07 NBG2 */
{0x67cf3548u,1,375,904,420,507,64}, /* STG08 NBG1 */
{0x67cf3548u,2,280,917,363,565,64}, /* STG08 NBG2 */
{0x80562523u,1,245,768,245,362,64}, /* STG09 NBG1 */
{0x80562523u,2,272,967,347,580,64}, /* STG09 NBG2 */
{0xe0cbcf19u,2,32,480,62,97,64}, /* STG0B NBG2 */
{0x5e54a958u,1,397,912,420,507,64}, /* STG0C NBG1 */
{0x5e54a958u,2,288,992,362,566,64}, /* STG0C NBG2 */
{0x65ee8104u,1,304,906,374,554,64}, /* STG0D NBG1 */
{0xc443cb9eu,1,320,960,352,576,64}, /* STG0E NBG1 */
{0x1f1cc7cbu,1,325,955,392,536,64}, /* STG0F NBG1 */
{0x1f1cc7cbu,2,48,480,75,100,64}, /* STG0F NBG2 */
{0xbc3c6f03u,1,288,960,358,569,64}, /* STG10 NBG1 */
{0x51db7208u,1,256,905,375,553,64}, /* STG11 NBG1 */
{0x771b45cbu,1,304,912,368,560,64}, /* STG13 NBG1 */
{0x6668bb75u,2,103,664,103,312,64}, /* STG15 NBG2 */
{0x1bfdea7bu,1,352,928,400,528,64}, /* STG16 NBG1 */
{0x1bfdea7bu,2,16,496,48,112,64}, /* STG16 NBG2 */
{0xe95fdf96u,2,263,1024,340,587,64}, /* STG18 NBG2 */
{0xd9b3d3d2u,1,352,928,402,525,64}, /* STG19 NBG1 */
{0xd9b3d3d2u,2,400,880,433,494,64}, /* STG19 NBG2 */
{0x0ef62640u,2,373,976,374,554,64}, /* STG1A NBG2 */
{0x94a1129fu,1,357,1024,357,571,64}, /* STG1B NBG1 */
{0x6dbcc99eu,1,256,768,293,378,64}, /* STG1C NBG1 */
{0xd4bb1602u,1,256,768,296,408,80}, /* STG1D NBG1 */
{0x2c8c9077u,1,384,1024,400,528,64}, /* STG21 NBG1 */
{0x713375efu,2,352,928,400,528,64}, /* STG22 NBG2 */
{0x51e035a2u,1,256,752,297,374,64}, /* STG23 NBG1 */
{0x51e035a2u,2,515,1020,515,668,64}, /* STG23 NBG2 */
{0x662002f9u,1,256,768,294,378,80}, /* STG25 NBG1 */
};
