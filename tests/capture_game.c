// EDUCATIONAL: stdio writes the captured frame as a binary PPM image on standard output.
#include <stdio.h>
// EDUCATIONAL: assert documents that the capture really reached combat.
#include <assert.h>
// EDUCATIONAL: The real cartridge source is compiled on the host so captures show actual game logic.
#include "../src/game.c"
// EDUCATIONAL: The renderer header is generated from upstream PRG32 software rasterizer excerpts.
#include "capture_renderer.h"
// EDUCATIONAL: Shared host mocks provide input, audio, saves and multiplayer without device drivers.
#include "prg32_mock.h"
// EDUCATIONAL: Locking is a no-op on the single-threaded host renderer.
void prg32_gfx_lock(void){}
// EDUCATIONAL: Unlocking is likewise a no-op.
void prg32_gfx_unlock(void){}
// EDUCATIONAL: Precondition none; plays from power-on into stage 1 combat and prints one 320x200 frame; O(frames*pixels).
int main(void){
// EDUCATIONAL: tick counts frames, x and y walk the framebuffer.
int tick,x,y;grendizer_c_init();
// EDUCATIONAL: START opens the title, START again picks 1 PLAYER, then A fires once combat begins.
for(tick=0;tick<420;tick++){mock_input=(tick==0||tick==2)?PRG32_BTN_START:(tick>=400&&(tick&1)?PRG32_BTN_A:0);grendizer_c_update();grendizer_c_draw();}
// EDUCATIONAL: The capture must show stage 1 gameplay with the player alive.
assert(state==ST_PLAY&&stage==1&&lives>0);
// EDUCATIONAL: PPM header: binary RGB, 320 by 200 pixels, 8 bits per channel.
printf("P6\n320 200\n255\n");
// EDUCATIONAL: Expand each RGB565 pixel below the status band into three 8-bit channels.
for(y=0;y<200;y++)for(x=0;x<320;x++){uint16_t p=g_fb[(y+PRG32_VIEWPORT_Y)*320+x];putchar(((p>>11)&31)*255/31);putchar(((p>>5)&63)*255/63);putchar((p&31)*255/31);}
// EDUCATIONAL: Report a write error through the process exit status.
return ferror(stdout)?1:0;
// EDUCATIONAL: End of the capture program.
}
