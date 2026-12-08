// EDUCATIONAL: Import the portable PRG32 cartridge interface: graphics, input, audio, saves and multiplayer.
#include "prg32.h"
// EDUCATIONAL: Import generated sprite atlas offsets and dimensions (integers, never pointers).
#include "sprites.h"
// EDUCATIONAL: Compile the generated atlas into this single translation unit, as the portable builder expects.
#include "sprites.c"
// EDUCATIONAL: Import the generated soundtrack declarations: module size, song numbers and order lists.
#include "soundtrack.h"
// EDUCATIONAL: Compile the generated ProTracker module bytes into the same translation unit.
#include "soundtrack.c"

// EDUCATIONAL: Documentation block retained to state provenance and intent.
/*
// EDUCATIONAL: Title line of the documentation block.
 * Vega Assault 2 - unofficial, non-commercial fan tribute and teaching project.
// EDUCATIONAL: Provenance line: everything audiovisual here is project-authored.
 * Code, pixel art, music and sound effects in this package are original.
// EDUCATIONAL: Close the documentation block.
 */

// EDUCATIONAL: Logical viewport width in pixels, fixed by the portable display ABI.
#define SW 320
// EDUCATIONAL: Logical viewport height in pixels; the firmware owns the bands above and below.
#define SH 200
// EDUCATIONAL: The head-up display occupies the first 18 rows of the viewport.
#define HUD_H 18
// EDUCATIONAL: Five missions: Earth, sky, sea, underground and the Moon.
#define STAGE_COUNT 5
// EDUCATIONAL: Enemies destroyed in a stage before its boss appears.
#define BOSS_KILLS 20
// EDUCATIONAL: Fixed pool sizes: every entity lives in a static array, so memory never grows.
#define MAX_ENEMIES 10
// EDUCATIONAL: Player projectiles, including wingman shots, share one pool.
#define MAX_SHOTS 16
// EDUCATIONAL: Hostile projectiles have their own pool so enemies cannot starve the player.
#define MAX_ESHOTS 18
// EDUCATIONAL: Explosion sparks are short-lived cosmetic particles.
#define MAX_PARTICLES 28
// EDUCATIONAL: At most three power-up capsules fall at once.
#define MAX_PICKUPS 3
// EDUCATIONAL: Background stars for space scenes and menus.
#define MAX_STARS 32
// EDUCATIONAL: Up to three remote wingmen are shown in network co-op.
#define MAX_WINGMEN 3

// EDUCATIONAL: Finite-state machine: attract loop with prologue and demo play.
#define ST_ATTRACT 0
// EDUCATIONAL: Title menu choosing solo play or network co-op.
#define ST_TITLE 1
// EDUCATIONAL: Mission card with lore before each stage.
#define ST_STAGE_INTRO 2
// EDUCATIONAL: Docking animation between Grendizer and a support Spazer.
#define ST_TRANSFORM 3
// EDUCATIONAL: Wave combat.
#define ST_PLAY 4
// EDUCATIONAL: Boss combat, including its entry and destruction.
#define ST_BOSS 5
// EDUCATIONAL: Terminal state after the last life is lost.
#define ST_OVER 6
// EDUCATIONAL: Terminal state after the campaign is won.
#define ST_WIN 7
// EDUCATIONAL: Frozen combat; previous_state remembers what to resume.
#define ST_PAUSE 8
// EDUCATIONAL: Secret-base takeoff cinematic at the start of a run.
#define ST_LAUNCH 9
// EDUCATIONAL: Special Cosmo assembly cinematic before the Moon.
#define ST_COSMO 10
// EDUCATIONAL: Moon-base destruction and flight-home epilogue.
#define ST_ENDING 11
// EDUCATIONAL: Network co-op lobby: join a room and wait for wingmen.
#define ST_LOBBY 12

// EDUCATIONAL: Attract pages cycle while nobody plays.
#define PAGE_LOGO 0
// EDUCATIONAL: Typewriter prologue telling the story so far.
#define PAGE_STORY 1
// EDUCATIONAL: Autopilot demonstration of all five stages.
#define PAGE_DEMO 2
// EDUCATIONAL: Controls, weapons and enemy file.
#define PAGE_HELP 3
// EDUCATIONAL: Saved high score.
#define PAGE_SCORES 4

// EDUCATIONAL: Player weapon kinds stored in Shot.kind.
#define W_SCREW 0
// EDUCATIONAL: Paired boomerang blades.
#define W_HARKEN 1
// EDUCATIONAL: Energy beam from the head crest.
#define W_THUNDER 2
// EDUCATIONAL: A shot fired by a detached Spazer, an escort or a network wingman.
#define W_ALLY 3

// EDUCATIONAL: Sample numbers in build/audio.block, in tools/generate_sfx.py order.
#define SFX_SHOT 0
// EDUCATIONAL: Double Harken blade swish.
#define SFX_HARKEN 1
// EDUCATIONAL: Space Thunder discharge.
#define SFX_THUNDER 2
// EDUCATIONAL: Explosion.
#define SFX_BOOM 3
// EDUCATIONAL: Metallic hit on armour.
#define SFX_HIT 4
// EDUCATIONAL: Docking clunk and servo whir.
#define SFX_DOCK 5
// EDUCATIONAL: Power-up arpeggio.
#define SFX_POWER 6
// EDUCATIONAL: Boss warning klaxon.
#define SFX_ALARM 7
// EDUCATIONAL: Hostile laser blip.
#define SFX_ESHOT 8
// EDUCATIONAL: SFX are stored at 11025 Hz; pitch 512 in Q10 plays them at the engine's 22050 Hz.
#define SFX_PITCH 512

// EDUCATIONAL: Enemy behaviour modes: flying into formation.
#define EM_ENTER 0
// EDUCATIONAL: Holding a formation slot and firing.
#define EM_HOLD 1
// EDUCATIONAL: Diving at the player.
#define EM_DIVE 2

// EDUCATIONAL: Power-up capsule kinds: energy refill.
#define PK_ENERGY 0
// EDUCATIONAL: Weapon power level.
#define PK_POWER 1
// EDUCATIONAL: Temporary barrier.
#define PK_SHIELD 2

// EDUCATIONAL: Music bus volume (255 is unity); a little below the effects keeps them audible.
#define MUSIC_VOLUME 205
// EDUCATIONAL: Save slot 0 holds the high score; the magic word detects foreign or empty data.
#define SAVE_MAGIC 0x56474132u
// EDUCATIONAL: Multiplayer room name: only consoles running this game and protocol meet.
#define NET_SIGNATURE "vega-assault-coop-2"
// EDUCATIONAL: Bit 0 of the published flags: the player is in combat.
#define NF_ALIVE 1u
// EDUCATIONAL: Bit 1: the player flies the combined Spazer form.
#define NF_SPAZER 2u

// EDUCATIONAL: A player or allied projectile; all fields are plain integers.
typedef struct { int x, y, dx, dy, kind, damage, life, active; } Shot;
// EDUCATIONAL: An enemy with formation slot (tx, ty), behaviour mode and hit-flash timer.
typedef struct { int x, y, tx, ty, dx, dy, kind, hp, phase, mode, flash, active; } Enemy;
// EDUCATIONAL: A hostile projectile.
typedef struct { int x, y, dx, dy, kind, active; } EShot;
// EDUCATIONAL: An explosion spark; life 0 marks a free slot.
typedef struct { int x, y, dx, dy, life, color; } Particle;
// EDUCATIONAL: A falling power-up capsule.
typedef struct { int x, y, kind, active; } Pickup;
// EDUCATIONAL: A star with its own speed for three-layer parallax.
typedef struct { int x, y, s; } Star;
// EDUCATIONAL: A remote co-op player as last reported by the multiplayer service.
typedef struct { uint32_t id; int x, y, sx, sy, flags, shots, present, stale; } Wingman;
// EDUCATIONAL: The persistent record written to save slot 0 (16 bytes, fixed layout).
typedef struct { uint32_t magic, hiscore, best_stage, clears; } SaveRecord;

// EDUCATIONAL: Global phase, previous phase (for pause), tick counters and attract page.
static int state, previous_state, frame, timer, attract_page;
// EDUCATIONAL: Player position, lives, score, stage and stage progress.
static int px, py, lives, score, stage, stage_kills, total_kills;
// EDUCATIONAL: Resources: energy for Space Thunder, combo multiplier, power level, shield and damage protection.
static int energy, combo, power, shield, invuln, next_extend;
// EDUCATIONAL: Weapon cooldowns and form (1 combined Spazer flight, 0 detached Robot).
static int screw_cd, harken_cd, thunder_cd, spazer_mode;
// EDUCATIONAL: Boss position, motion, health and pattern clocks.
static int boss_x, boss_y, boss_dx, boss_hp, boss_max, boss_phase, boss_timer;
// EDUCATIONAL: Boss presentation: hit flash, entry descent and destruction countdown.
static int boss_flash, boss_entering, boss_dying;
// EDUCATIONAL: Background scroll position, screen shake and wave pacing.
static int stage_scroll, shake, dive_timer, wave_number;
// EDUCATIONAL: Attract demo flag, demo segment and the title-menu cursor.
static int demo, demo_segment, menu_choice;
// EDUCATIONAL: Network state: co-op chosen, service initialised, room joined, shots published.
static int net_mode, net_ready, net_joined, net_shots;
// EDUCATIONAL: Currently playing song (-1 none) and the persistent high score.
static int current_song, hiscore, best_stage, clears;
// EDUCATIONAL: Previous input for edge detection and the deterministic random state.
static uint32_t old_input, rng;
// EDUCATIONAL: Camera offset used for screen shake; applied to world drawing only.
static int cam_x, cam_y;
// EDUCATIONAL: Fixed entity pools.
static Shot shots[MAX_SHOTS];
// EDUCATIONAL: Enemy pool.
static Enemy enemies[MAX_ENEMIES];
// EDUCATIONAL: Hostile projectile pool.
static EShot eshots[MAX_ESHOTS];
// EDUCATIONAL: Particle pool.
static Particle particles[MAX_PARTICLES];
// EDUCATIONAL: Capsule pool.
static Pickup pickups[MAX_PICKUPS];
// EDUCATIONAL: Star pool.
static Star stars[MAX_STARS];
// EDUCATIONAL: Remote wingmen pool.
static Wingman wingmen[MAX_WINGMEN];

// EDUCATIONAL: One period of a sine wave in 32 steps, scaled to +-63, for smooth integer motion.
static const int8_t sine32[32]={0,12,24,35,45,53,59,62,63,62,59,53,45,35,24,12,0,-12,-24,-35,-45,-53,-59,-62,-63,-62,-59,-53,-45,-35,-24,-12};
// EDUCATIONAL: Eight spark directions (dx, dy pairs) used by explosions.
static const int8_t burst_dir[16]={3,0,2,2,0,3,-2,2,-3,0,-2,-2,0,-3,2,-2};
// EDUCATIONAL: A fixed ridge profile for distant mountains, one height per 16-pixel column.
static const uint8_t ridge[21]={22,30,41,36,28,44,52,47,38,31,26,35,46,58,49,40,33,29,37,45,30};
// EDUCATIONAL: Mission titles as a fixed character matrix: no pointer table, so no relocation is needed.
static const char mission_names[5][16]={"EARTH DEFENSE","DOUBLE SPAZER","MARINE SPAZER","DRILL SPAZER","SKULL MOON"};
// EDUCATIONAL: Three lore lines per mission card (original wording, a tribute to the series' premise).
static const char lore[5][3][30]={{"VEGA SAUCERS RAID THE","SPACE SCIENCE LAB.","DUKE FLEED: GRENDIZER, GO!"},{"KOJI KABUTO JOINS","THE BATTLE IN THE SKY","WITH THE DOUBLE SPAZER."},{"HIKARU MAKIBA DIVES","TO THE SEA FLOOR IN","THE MARINE SPAZER."},{"MARIA GRACE FLEED","DRILLS UNDER THE EARTH","TO REACH VEGA'S MINE."},{"KING VEGA WAITS IN","THE SKULL MOON BASE","ON THE FAR SIDE."}};
// EDUCATIONAL: Boss names, one per stage, in a fixed matrix.
static const char boss_names[5][20]={"VEGA BEAST","BLACKY'S SKY BEAST","SEA TYRANT","GANDAL'S BORER","SKULL MOON BASE"};
// EDUCATIONAL: The attract-mode prologue, revealed one character at a time.
static const char prologue[8][34]={"PLANET FLEED FELL TO KING VEGA.","ITS PRINCE, DUKE FLEED, FLED","WITH THE ROBOT GRENDIZER AND","FOUND A NEW HOME ON EARTH.","NOW VEGA STRIKES FROM THE","SKULL MOON BASE. WITH KOJI,","HIKARU AND MARIA BESIDE HIM,","DUKE FLIES TO DEFEND THE EARTH."};
// EDUCATIONAL: Co-op wingmen take the names of the three support pilots.
static const char pilot_names[3][8]={"KOJI","HIKARU","MARIA"};
// EDUCATIONAL: Background gradients: eight RGB565 bands per stage, top to bottom.
static const uint16_t gradients[5][8]={{0x1129,0x194b,0x298d,0x41cf,0x7a2f,0xb30c,0xe40a,0xfd2a},{0x1a9f,0x2b1f,0x3b9f,0x4c1f,0x5c9f,0x6d1f,0x7d7f,0x9e1f},{0x03b5,0x0332,0x02cf,0x024c,0x01ea,0x0188,0x0126,0x00c4},{0x2104,0x28e3,0x3103,0x3923,0x4143,0x4963,0x5183,0x61a3},{0x0000,0x0001,0x0002,0x0003,0x0004,0x0805,0x0806,0x1007}};

// EDUCATIONAL: Precondition none; advances the linear congruential generator; O(1); deterministic for a fixed seed.
static uint32_t rnd(void){
// EDUCATIONAL: Numerical Recipes constants give a full 2^32 period with unsigned wraparound.
rng=rng*1664525u+1013904223u;
// EDUCATIONAL: Return the new state; callers use modulo or bit masks.
return rng;
// EDUCATIONAL: End of the generator.
}
// EDUCATIONAL: Axis-aligned rectangle overlap test used for every collision; O(1).
static int hit(int ax,int ay,int aw,int ah,int bx,int by,int bw,int bh){return ax<bx+bw&&ax+aw>bx&&ay<by+bh&&ay+ah>by;}
// EDUCATIONAL: Map a screen x to a stereo pan in -56..56: sounds follow the action yet never leave one speaker silent (mono-safe).
static int panx(int x){int p=(x*112)/SW-56;if(p<-56)p=-56;if(p>56)p=56;return p;}
// EDUCATIONAL: Clamp v to lo..hi; O(1).
static int clampi(int v,int lo,int hi){return v<lo?lo:(v>hi?hi:v);}
// EDUCATIONAL: Play one effect on the SFX bus at its natural pitch scaled by pitch_pct, panned by x.
static void sfx(int id,int volume,int pitch_pct,int x){prg32_audio_play_sample_pan((uint16_t)id,(uint8_t)volume,(uint16_t)(SFX_PITCH*pitch_pct/100),(int8_t)panx(x));}

// EDUCATIONAL: Precondition: v and out with room for 11 bytes; writes decimal digits; O(digits); no ABI calls.
static void num(unsigned int v,char *o){
// EDUCATIONAL: Digits are produced least significant first into a temporary buffer.
char t[11];int n=0,i;
// EDUCATIONAL: Zero is a special case because the loop below emits nothing for it.
if(!v){o[0]='0';o[1]=0;return;}
// EDUCATIONAL: Peel decimal digits with division and remainder.
while(v&&n<10){t[n++]=(char)('0'+v%10);v/=10;}
// EDUCATIONAL: Reverse into the output and terminate the string.
for(i=0;i<n;i++)o[i]=t[n-1-i];o[n]=0;
// EDUCATIONAL: End of the conversion.
}
// EDUCATIONAL: Precondition: out holds digits+1 bytes; writes v zero-padded to a fixed width, as arcade scores are shown.
static void num_pad(unsigned int v,int digits,char *o){int i;for(i=digits-1;i>=0;i--){o[i]=(char)('0'+v%10);v/=10;}o[digits]=0;}
// EDUCATIONAL: Length of a NUL-terminated string; O(length); avoids depending on a C library.
static int slen(const char *s){int n=0;while(s[n])n++;return n;}
// EDUCATIONAL: Draw text horizontally centred in the 40-column viewport using the native 8x8 font.
static void text_c(int y,const char *s,uint16_t fg){prg32_gfx_text8((SW-slen(s)*8)/2,y,s,fg,PRG32_COLOR_BLACK);}
// EDUCATIONAL: Same as text_c but with a background colour that matches the scene behind it.
static void text_cb(int y,const char *s,uint16_t fg,uint16_t bg){prg32_gfx_text8((SW-slen(s)*8)/2,y,s,fg,bg);}
// EDUCATIONAL: A world-space rectangle: the camera (screen-shake) offset is added here.
static void wrect(int x,int y,int w,int h,uint16_t c){prg32_gfx_rect(x+cam_x,y+cam_y,w,h,c);}

// EDUCATIONAL: Precondition: song is a SONG_* number or -1; changes current_song and module bytes 950..1079; O(128); calls the PRG32 MOD player.
static void music_play(int song){
// EDUCATIONAL: Loop index over the 128-entry order list.
int i;
// EDUCATIONAL: Restarting the same song would jump back to its first bar, so a repeated request does nothing.
if(song==current_song)return;
// EDUCATIONAL: Stop first: the engine reads the module in place and must never see it half-rewritten.
prg32_audio_mod_stop();
// EDUCATIONAL: Remember the request even when it is silence.
current_song=song;
// EDUCATIONAL: -1 means no music.
if(song<0)return;
// EDUCATIONAL: Byte 950 is the song length in orders.
soundtrack_mod[950]=soundtrack_lengths[song];
// EDUCATIONAL: Byte 951 is the restart position used by PRG32_AUDIO_MOD_LOOP.
soundtrack_mod[951]=0;
// EDUCATIONAL: Bytes 952..1079 are the order list; unused entries keep naming the highest pattern so sample offsets stay fixed.
for(i=0;i<128;i++)soundtrack_mod[952+i]=(uint8_t)(i<SOUNDTRACK_MAX_ORDERS?soundtrack_orders[song][i]:SOUNDTRACK_PAD_PATTERN);
// EDUCATIONAL: Start the song; a nonzero result (old firmware, no audio) simply leaves the game silent.
prg32_audio_mod_play(soundtrack_mod,SOUNDTRACK_SIZE,(uint8_t)(soundtrack_loops[song]?PRG32_AUDIO_MOD_LOOP:0));
// EDUCATIONAL: End of song selection.
}
// EDUCATIONAL: Precondition: valid state; returns which song belongs to the current phase; O(1), no side effects.
static int song_for_state(void){
// EDUCATIONAL: Menus and the lobby share the title theme; the demo plays the real stage music.
if((state==ST_ATTRACT&&!demo)||state==ST_TITLE||state==ST_LOBBY)return SONG_TITLE;
// EDUCATIONAL: Takeoff and Special Cosmo use the fanfare.
if(state==ST_LAUNCH||state==ST_COSMO)return SONG_FANFARE;
// EDUCATIONAL: The epilogue and victory screen share the victory theme.
if(state==ST_ENDING||state==ST_WIN)return SONG_VICTORY;
// EDUCATIONAL: Defeat plays a short lament once.
if(state==ST_OVER)return SONG_GAME_OVER;
// EDUCATIONAL: Every boss fight uses the boss theme.
if(state==ST_BOSS)return SONG_BOSS;
// EDUCATIONAL: The Moon has its own theme.
if(stage==5)return SONG_MOON;
// EDUCATIONAL: Sea and underground share the darker theme; Earth and sky the flight theme.
return stage>=3?SONG_STAGE_B:SONG_STAGE_A;
// EDUCATIONAL: End of the music map.
}

// EDUCATIONAL: Precondition none; reads save slot 0 into the high-score fields; O(1); calls the portable save ABI.
static void save_load(void){
// EDUCATIONAL: A zeroed record is the default when nothing valid is stored.
SaveRecord r={0,0,0,0};
// EDUCATIONAL: prg32_save_read returns the stored size, or a negative error when the slot is empty.
if(prg32_save_read(0,&r,sizeof r)==(int)sizeof r&&r.magic==SAVE_MAGIC){hiscore=(int)r.hiscore;best_stage=(int)r.best_stage;clears=(int)r.clears;}
// EDUCATIONAL: End of loading.
}
// EDUCATIONAL: Precondition: a run just ended; writes slot 0 only when a record improved; O(1); flash writes are rate-limited by the firmware.
static void save_store(int cleared){
// EDUCATIONAL: The record to write if anything improved.
SaveRecord r;int better=0;
// EDUCATIONAL: The demo never touches persistent data.
if(demo)return;
// EDUCATIONAL: Compare each field with the stored best.
if(score>hiscore){hiscore=score;better=1;}
// EDUCATIONAL: The furthest stage reached is remembered too.
if(stage>best_stage){best_stage=stage;better=1;}
// EDUCATIONAL: Each campaign clear increments a counter.
if(cleared){clears++;better=1;}
// EDUCATIONAL: Skip the flash write entirely when nothing changed (saves wear).
if(!better)return;
// EDUCATIONAL: Fill the fixed-layout record.
r.magic=SAVE_MAGIC;r.hiscore=(uint32_t)hiscore;r.best_stage=(uint32_t)best_stage;r.clears=(uint32_t)clears;
// EDUCATIONAL: Schema 1 identifies this record layout; a busy store simply keeps the old record.
prg32_save_write(0,1,&r,sizeof r);
// EDUCATIONAL: End of saving.
}

// EDUCATIONAL: Precondition none; empties every gameplay pool; O(total pool sizes); no ABI calls.
static void clear_entities(void){
// EDUCATIONAL: One index reused for all pools.
int i;
// EDUCATIONAL: Deactivate player shots.
for(i=0;i<MAX_SHOTS;i++)shots[i].active=0;
// EDUCATIONAL: Deactivate enemies.
for(i=0;i<MAX_ENEMIES;i++)enemies[i].active=0;
// EDUCATIONAL: Deactivate hostile shots.
for(i=0;i<MAX_ESHOTS;i++)eshots[i].active=0;
// EDUCATIONAL: Free all particles.
for(i=0;i<MAX_PARTICLES;i++)particles[i].life=0;
// EDUCATIONAL: Remove capsules.
for(i=0;i<MAX_PICKUPS;i++)pickups[i].active=0;
// EDUCATIONAL: End of the reset.
}
// EDUCATIONAL: Precondition none; scatters stars over the viewport with three speeds; O(MAX_STARS); consumes random numbers.
static void init_stars(void){int i;for(i=0;i<MAX_STARS;i++){stars[i].x=(int)(rnd()%SW);stars[i].y=(int)(rnd()%SH);stars[i].s=1+(int)(rnd()%3u);}}
// EDUCATIONAL: Precondition none; moves stars down by their speed and wraps them to the top; O(MAX_STARS).
static void update_stars(void){int i;for(i=0;i<MAX_STARS;i++){stars[i].y+=stars[i].s;if(stars[i].y>=SH){stars[i].y=HUD_H;stars[i].x=(int)(rnd()%SW);}}}
// EDUCATIONAL: Precondition: position on screen; spawns n sparks of one colour at (x,y); O(MAX_PARTICLES); cosmetic only.
static void burst(int x,int y,int n,uint16_t color){
// EDUCATIONAL: i scans the pool, k counts sparks placed.
int i,k=0;
// EDUCATIONAL: Fill free particle slots until n sparks exist or the pool is full.
for(i=0;i<MAX_PARTICLES&&k<n;i++)if(particles[i].life==0){Particle *p=&particles[i];p->x=x;p->y=y;p->dx=burst_dir[(k*2)&15]*(1+k/8);p->dy=burst_dir[(k*2+1)&15]*(1+k/8);p->life=10+(k&3)*3;p->color=color;k++;}
// EDUCATIONAL: End of the burst.
}

// EDUCATIONAL: Precondition: stage set; resets per-stage state and shows the mission card; O(pools); music follows on the next update.
static void start_stage_intro(void){clear_entities();timer=0;state=ST_STAGE_INTRO;spazer_mode=1;px=148;py=160;stage_scroll=0;stage_kills=0;wave_number=0;shake=0;}
// EDUCATIONAL: Precondition none; resets a complete run with a fixed seed so the same inputs replay identically; O(pools).
static void reset_run(void){
// EDUCATIONAL: Starting resources.
lives=3;score=0;stage=1;energy=5;combo=0;power=0;shield=0;invuln=0;next_extend=30000;total_kills=0;
// EDUCATIONAL: Cooldowns start ready and the craft starts combined.
screw_cd=harken_cd=thunder_cd=0;spazer_mode=1;frame=0;net_shots=0;
// EDUCATIONAL: A fixed seed makes enemy decisions reproducible.
rng=0x4752454eu;init_stars();
// EDUCATIONAL: End of the run reset.
}
// EDUCATIONAL: Precondition: title or lobby; begins a real run with the takeoff cinematic.
static void new_game(void){reset_run();start_stage_intro();state=ST_LAUNCH;demo=0;}

// EDUCATIONAL: Precondition: slot < MAX_ENEMIES; places one enemy outside the screen heading for its formation slot; O(1).
static void spawn_enemy(int slot,int kind){
// EDUCATIONAL: Address the fixed slot directly.
Enemy *e=&enemies[slot];
// EDUCATIONAL: Formation home: two rows of five, spaced across the screen.
e->tx=28+(slot%5)*60;e->ty=34+(slot/5)*26;
// EDUCATIONAL: Entry starts above the screen, offset sideways and staggered in time by height.
e->x=e->tx+((slot&1)?-90:90);e->y=-20-slot*12;
// EDUCATIONAL: Family, health scaled with stage, and a random phase so fire timers differ.
e->kind=kind;e->hp=1+kind/2+stage/2;e->phase=(int)(rnd()%64u);
// EDUCATIONAL: Start in the entry mode with no hit flash.
e->mode=EM_ENTER;e->flash=0;e->dx=(rnd()&1u)?1:-1;e->dy=2;e->active=1;
// EDUCATIONAL: End of spawning.
}
// EDUCATIONAL: Precondition none; counts active enemies; O(MAX_ENEMIES).
static int alive_enemies(void){int i,n=0;for(i=0;i<MAX_ENEMIES;i++)if(enemies[i].active)n++;return n;}
// EDUCATIONAL: Precondition: combat; fills every slot with a new wave mixing all five families; O(MAX_ENEMIES).
static void fill_wave(void){int i;wave_number++;for(i=0;i<MAX_ENEMIES;i++)spawn_enemy(i,(i+stage+wave_number)%5);dive_timer=120;}

// EDUCATIONAL: Precondition: valid coordinates; uses the first free hostile slot, if any; O(MAX_ESHOTS).
static void enemy_fire(int x,int y,int dx,int dy,int kind){int i;for(i=0;i<MAX_ESHOTS;i++)if(!eshots[i].active){eshots[i].x=x;eshots[i].y=y;eshots[i].dx=dx;eshots[i].dy=dy;eshots[i].kind=kind;eshots[i].active=1;return;}}
// EDUCATIONAL: Precondition: shooter at (x,y); fires a shot whose horizontal speed leans toward the player; O(MAX_ESHOTS).
static void enemy_aim(int x,int y,int speed){int dx=(px+12-x)/24;enemy_fire(x,y,clampi(dx,-3,3),speed,2);}

// EDUCATIONAL: Precondition: combat; applies one hit unless protected; may end the run; plays portable audio.
static void player_damage(void){
// EDUCATIONAL: Recent damage, the shield and the demo autopilot all make the player untouchable.
if(invuln||shield||demo)return;
// EDUCATIONAL: Lose a life, gain protection, lose the combo and one power level.
lives--;invuln=90;combo=0;if(power>0)power--;
// EDUCATIONAL: Visual and audio feedback centred on the craft.
burst(px+12,py+12,12,PRG32_COLOR_YELLOW);shake=8;sfx(SFX_BOOM,230,80,px);
// EDUCATIONAL: The last life ends the run and records the result.
if(lives<=0){state=ST_OVER;timer=0;save_store(0);}
// EDUCATIONAL: End of damage handling.
}
// EDUCATIONAL: Precondition: kill counter just increased; drops a capsule on every sixth kill; O(MAX_PICKUPS).
static void maybe_drop(int x,int y){int i;if(total_kills%6)return;for(i=0;i<MAX_PICKUPS;i++)if(!pickups[i].active){pickups[i].x=x;pickups[i].y=y;pickups[i].kind=(total_kills/6)%3;pickups[i].active=1;return;}}
// EDUCATIONAL: Precondition: active enemy; scores it, rewards energy, explodes and may drop a capsule; plays portable audio.
static void kill_enemy(Enemy *e){
// EDUCATIONAL: Score grows with enemy family and the running combo.
score+=120+e->kind*55+combo*15;if(combo<9)combo++;
// EDUCATIONAL: Progress counters drive boss arrival and capsule drops.
stage_kills++;total_kills++;if(energy<9)energy++;
// EDUCATIONAL: Feedback: sparks, sound panned to the enemy.
burst(e->x+8,e->y+8,8,(uint16_t)(e->kind&1?0xfd20:PRG32_COLOR_YELLOW));sfx(SFX_BOOM,150,110,e->x);
// EDUCATIONAL: Capsules come from the kill position.
maybe_drop(e->x+4,e->y+4);e->active=0;
// EDUCATIONAL: End of the kill.
}

// EDUCATIONAL: Precondition: initialized pool; counts free player-shot slots so weapons can commit atomically; O(MAX_SHOTS).
static int free_shots(void){int i,n=0;for(i=0;i<MAX_SHOTS;i++)if(!shots[i].active)n++;return n;}
// EDUCATIONAL: Precondition: a free slot exists; inserts one projectile; O(MAX_SHOTS).
static void shot_add(int kind,int x,int y,int dx,int dy,int damage,int life){int i;for(i=0;i<MAX_SHOTS;i++)if(!shots[i].active){Shot *s=&shots[i];s->x=x;s->y=y;s->dx=dx;s->dy=dy;s->kind=kind;s->damage=damage;s->life=life;s->active=1;return;}}
// EDUCATIONAL: Precondition: combat input; Screw Crusher fires 1, 2 or 3 spinning shots by power level; all-or-nothing; plays SFX.
static void fire_screw(void){
// EDUCATIONAL: Shots needed at this power level and the robot's doubled damage.
int need=1+power,dmg=spazer_mode?1:2;
// EDUCATIONAL: Refuse before any side effect if the cooldown runs or the pool lacks room for the whole volley.
if(screw_cd||free_shots()<need)return;
// EDUCATIONAL: The centre shot always flies.
shot_add(W_SCREW,px+10,py-5,0,-7,dmg,35);
// EDUCATIONAL: Power level 1 adds a second shot angled right; level 2 a third angled left.
if(power>=1)shot_add(W_SCREW,px+16,py-2,1,-7,dmg,35);
// EDUCATIONAL: The third shot completes the spread.
if(power>=2)shot_add(W_SCREW,px+4,py-2,-1,-7,dmg,35);
// EDUCATIONAL: Cooldown, multiplayer shot counter and the firing sound.
screw_cd=6;net_shots++;sfx(SFX_SHOT,150,100+power*6,px);
// EDUCATIONAL: End of the volley.
}
// EDUCATIONAL: Precondition: combat input; two Harken blades fly out and curve back; all-or-nothing; plays SFX.
static void fire_harken(void){if(harken_cd||free_shots()<2)return;shot_add(W_HARKEN,px+4,py+2,-2,-5,spazer_mode?2:4,44);shot_add(W_HARKEN,px+16,py+2,2,-5,spazer_mode?2:4,44);harken_cd=18;net_shots++;sfx(SFX_HARKEN,190,100,px);}
// EDUCATIONAL: Precondition: combat input; Space Thunder spends 3 energy on a twin beam; all-or-nothing; plays SFX.
static void fire_thunder(void){if(thunder_cd||energy<3||free_shots()<2)return;shot_add(W_THUNDER,px+8,py-2,0,-9,spazer_mode?4:8,26);shot_add(W_THUNDER,px+12,py-2,0,-9,spazer_mode?4:8,26);energy-=3;thunder_cd=44;shake=4;net_shots++;sfx(SFX_THUNDER,230,100,px);}

// EDUCATIONAL: Precondition: stage 2..4 intro finished; shows docking and plays the docking sound.
static void begin_transform(void){timer=0;state=ST_TRANSFORM;clear_entities();sfx(SFX_DOCK,200,100,SW/2);}
// EDUCATIONAL: Precondition: intro or docking finished; starts wave combat.
static void begin_play(void){timer=0;state=ST_PLAY;stage_kills=0;fill_wave();}
// EDUCATIONAL: Precondition: enough kills; clears the field, sounds the alarm and lets the boss descend.
static void begin_boss(void){
// EDUCATIONAL: Remove waves and all projectiles so the duel starts clean.
clear_entities();state=ST_BOSS;timer=0;
// EDUCATIONAL: The boss enters from above the screen; the Moon base sits still.
boss_x=136;boss_y=-30;boss_dx=stage==5?0:2;boss_phase=0;boss_timer=0;boss_flash=0;
// EDUCATIONAL: Health grows by stage; entry lasts until the boss reaches its line.
boss_max=34+stage*16;boss_hp=boss_max;boss_entering=1;boss_dying=0;
// EDUCATIONAL: Warn the player.
sfx(SFX_ALARM,200,100,SW/2);
// EDUCATIONAL: End of the boss setup.
}
// EDUCATIONAL: Precondition: boss destroyed; advances to the next stage, Special Cosmo or the epilogue.
static void next_stage(void){
// EDUCATIONAL: After the Moon the campaign ends.
if(stage>=STAGE_COUNT){clear_entities();state=ST_ENDING;timer=0;return;}
// EDUCATIONAL: Otherwise the next mission begins; before the Moon, the three Spazers assemble.
stage++;start_stage_intro();if(stage==5)state=ST_COSMO;
// EDUCATIONAL: End of stage advance.
}

// EDUCATIONAL: Precondition: a capsule touched the player; applies its effect; plays the power-up chime.
static void collect(int kind){
// EDUCATIONAL: Energy refills three charges of Space Thunder.
if(kind==PK_ENERGY)energy=clampi(energy+3,0,9);
// EDUCATIONAL: Power widens the Screw Crusher spread up to three shots; at maximum it scores instead.
else if(kind==PK_POWER){if(power<2)power++;else score+=1000;}
// EDUCATIONAL: The shield absorbs every hit for 8 seconds.
else shield=240;
// EDUCATIONAL: Bonus points and feedback.
score+=200;sfx(SFX_POWER,200,100,px);
// EDUCATIONAL: End of collection.
}
// EDUCATIONAL: Precondition: combat; moves capsules down and collects them on contact; O(MAX_PICKUPS).
static void update_pickups(void){int i;for(i=0;i<MAX_PICKUPS;i++){Pickup *k=&pickups[i];if(!k->active)continue;k->y++;if(k->y>SH){k->active=0;continue;}if(hit(k->x,k->y,10,10,px+2,py+2,20,20)){k->active=0;collect(k->kind);}}}
// EDUCATIONAL: Precondition none; moves and ages sparks; O(MAX_PARTICLES).
static void update_particles(void){int i;for(i=0;i<MAX_PARTICLES;i++)if(particles[i].life){particles[i].x+=particles[i].dx;particles[i].y+=particles[i].dy;particles[i].life--;}}

// EDUCATIONAL: Precondition: combat; moves player shots and resolves hits on enemies and the boss; O(MAX_SHOTS*MAX_ENEMIES); may advance the stage.
static void update_shots(void){
// EDUCATIONAL: i scans shots, j scans enemies.
int i,j;
// EDUCATIONAL: Visit every active shot once per tick.
for(i=0;i<MAX_SHOTS;i++){
// EDUCATIONAL: Work through a pointer to keep each access short.
Shot *s=&shots[i];if(!s->active)continue;
// EDUCATIONAL: Integer motion; Harken blades reverse sideways halfway through their flight.
s->x+=s->dx;s->y+=s->dy;if(s->kind==W_HARKEN&&s->life==28)s->dx=-s->dx;s->life--;
// EDUCATIONAL: Expire on timeout or when leaving the playfield.
if(s->life<=0||s->y<HUD_H||s->x<-8||s->x>SW+8){s->active=0;continue;}
// EDUCATIONAL: During a live boss fight, test the boss body.
if(state==ST_BOSS){if(!boss_entering&&!boss_dying&&hit(s->x,s->y,s->kind==W_THUNDER?8:5,8,boss_x,boss_y,48,24)){
// EDUCATIONAL: Damage, flash, consume the shot and score per damage point.
boss_hp-=s->damage;boss_flash=3;s->active=0;score+=30*s->damage;sfx(SFX_HIT,120,90+(boss_hp&7)*4,boss_x+24);
// EDUCATIONAL: The demo keeps its boss alive so the attract loop never ends the campaign.
if(demo&&boss_hp<1)boss_hp=1;
// EDUCATIONAL: Zero health starts the destruction sequence instead of changing stage at once.
if(boss_hp<=0){boss_dying=1;boss_timer=0;score+=1500*stage;sfx(SFX_BOOM,255,70,boss_x+24);}
// EDUCATIONAL: Close the boss-hit branch.
}continue;}
// EDUCATIONAL: In wave combat, the first overlapping enemy takes the hit.
for(j=0;j<MAX_ENEMIES;j++){Enemy *e=&enemies[j];if(e->active&&hit(s->x,s->y,6,8,e->x,e->y,16,16)){e->hp-=s->damage;e->flash=3;s->active=0;if(e->hp<=0)kill_enemy(e);else sfx(SFX_HIT,90,120,e->x);break;}}
// EDUCATIONAL: End of the per-shot loop.
}
// EDUCATIONAL: End of shot processing.
}
// EDUCATIONAL: Precondition: combat; moves hostile shots and damages the player; O(MAX_ESHOTS); may end the run.
static void update_eshots(void){int i;for(i=0;i<MAX_ESHOTS;i++){EShot *s=&eshots[i];if(!s->active)continue;s->x+=s->dx;s->y+=s->dy;if(s->kind==1&&((frame>>3)&1))s->x+=s->dx>=0?1:-1;if(s->x<-8||s->x>SW+8||s->y>SH||s->y<HUD_H-8){s->active=0;continue;}if(hit(s->x,s->y,4,6,px+8,py+6,8,12)){s->active=0;player_damage();if(state==ST_OVER)return;}}}

// EDUCATIONAL: Precondition: holding enemy; fires its family's pattern when its phase timer allows; O(MAX_ESHOTS).
static void enemy_attack(Enemy *e){
// EDUCATIONAL: Later stages fire more often; the shift keeps the period a power-of-two friendly integer.
int period=96-stage*10;
// EDUCATIONAL: Fire only on the family's own beat.
if(e->phase%period)return;
// EDUCATIONAL: Family 0 (blade): a straight pellet.
if(e->kind==0)enemy_fire(e->x+7,e->y+12,0,3,0);
// EDUCATIONAL: Family 1 (crawler): a drifting shot.
else if(e->kind==1)enemy_fire(e->x+7,e->y+12,e->dx,3,1);
// EDUCATIONAL: Family 2 (beast): a twin spread.
else if(e->kind==2){enemy_fire(e->x+4,e->y+10,-1,3,0);enemy_fire(e->x+10,e->y+10,1,3,0);}
// EDUCATIONAL: Family 3 (gunner): an aimed shot.
else if(e->kind==3)enemy_aim(e->x+7,e->y+12,3);
// EDUCATIONAL: Family 4 (saucer): a slow pellet.
else enemy_fire(e->x+7,e->y+12,0,2,0);
// EDUCATIONAL: A soft blip tells the player where fire comes from.
sfx(SFX_ESHOT,70,100,e->x);
// EDUCATIONAL: End of the attack pattern.
}
// EDUCATIONAL: Precondition: ST_PLAY; moves enemies through entry, formation and dives, fires, and refills waves; O(MAX_ENEMIES*MAX_ESHOTS).
static void update_enemies(void){
// EDUCATIONAL: i scans enemies; sway is the formation's shared side-to-side breathing.
int i,sway=sine32[(frame>>1)&31]*14/63;
// EDUCATIONAL: Choose a diver periodically: the scan starts at a random slot and takes the first holding enemy.
if(--dive_timer<=0){int k,start=(int)(rnd()%MAX_ENEMIES);for(k=0;k<MAX_ENEMIES;k++){Enemy *d=&enemies[(start+k)%MAX_ENEMIES];if(d->active&&d->mode==EM_HOLD){d->mode=EM_DIVE;d->dy=3+stage/2;d->dx=px>d->x?2:-2;break;}}dive_timer=clampi(110-stage*14,40,110);}
// EDUCATIONAL: Update every enemy.
for(i=0;i<MAX_ENEMIES;i++){
// EDUCATIONAL: Skip free slots.
Enemy *e=&enemies[i];if(!e->active)continue;
// EDUCATIONAL: Phase drives timers; the hit flash fades.
e->phase++;if(e->flash)e->flash--;
// EDUCATIONAL: Entry: step toward the formation slot, with a sine wobble for a curved path.
if(e->mode==EM_ENTER){e->x+=clampi(e->tx+sway-e->x,-3,3)+sine32[(e->phase*2)&31]/32;e->y+=clampi(e->ty-e->y,-3,3);if(e->y==e->ty&&e->x>=e->tx+sway-3&&e->x<=e->tx+sway+3)e->mode=EM_HOLD;}
// EDUCATIONAL: Holding: follow the swaying slot, bob gently and attack on the family beat.
else if(e->mode==EM_HOLD){e->x=e->tx+sway;e->y=e->ty+sine32[((frame>>2)+i*4)&31]/21;enemy_attack(e);}
// EDUCATIONAL: Diving: fall toward the player, steering every 8 ticks and firing once on the way.
else{e->y+=e->dy;if((e->phase&7)==0)e->dx=px+4>e->x?2:-2;e->x+=e->dx;if(e->y==72||e->y==73||e->y==74)enemy_aim(e->x+7,e->y+12,4);
// EDUCATIONAL: A diver that leaves the bottom re-enters from the top and returns to its slot.
if(e->y>SH){e->y=-20;e->mode=EM_ENTER;}}
// EDUCATIONAL: Ramming the player hurts both.
if(e->mode!=EM_ENTER||e->y>HUD_H){if(hit(e->x+2,e->y+2,12,12,px+6,py+4,12,16)){kill_enemy(e);player_damage();if(state==ST_OVER)return;}}
// EDUCATIONAL: End of the per-enemy update.
}
// EDUCATIONAL: The demo never triggers bosses by kills; a real run meets the boss after BOSS_KILLS.
if(alive_enemies()==0){if(stage_kills>=BOSS_KILLS&&!demo)begin_boss();else fill_wave();}
// EDUCATIONAL: End of the enemy update.
}

// EDUCATIONAL: Precondition: live boss; emits the stage's bullet pattern, denser when enraged; O(MAX_ESHOTS).
static void boss_fire_pattern(void){
// EDUCATIONAL: d is a direction, k a loop index; enraged doubles some patterns below half health.
int d,k,enraged=boss_hp*2<boss_max;
// EDUCATIONAL: Stage 1: a centre pellet and alternating side shots.
if(stage==1){enemy_fire(boss_x+24,boss_y+18,0,4,0);if((boss_phase&1)==0){enemy_fire(boss_x+8,boss_y+16,-1,3,1);enemy_fire(boss_x+40,boss_y+16,1,3,1);}}
// EDUCATIONAL: Stage 2: a sweeping fan from the wings.
else if(stage==2){d=(boss_phase%5)-2;enemy_fire(boss_x+24,boss_y+19,d,4,0);enemy_fire(boss_x+10,boss_y+17,-2,3,1);enemy_fire(boss_x+38,boss_y+17,2,3,1);}
// EDUCATIONAL: Stage 3: twin crossing streams like currents.
else if(stage==3){d=(boss_phase%5)-2;enemy_fire(boss_x+12,boss_y+19,d,3,1);enemy_fire(boss_x+36,boss_y+19,-d,3,1);}
// EDUCATIONAL: Stage 4: the borer sprays five fragments from its drills.
else if(stage==4){for(k=-2;k<=2;k++)enemy_fire(boss_x+(k<0?8:40),boss_y+22,k,3+(k==0),0);}
// EDUCATIONAL: Stage 5: a rotating spiral computed from the sine table.
else{d=boss_phase*5;enemy_fire(boss_x+24,boss_y+16,sine32[d&31]/21,2+(sine32[(d+8)&31]+63)/42,1);enemy_fire(boss_x+24,boss_y+16,-sine32[d&31]/21,2+(sine32[(d+8)&31]+63)/42,1);}
// EDUCATIONAL: Below half health every boss adds an aimed shot.
if(enraged&&(boss_phase&1))enemy_aim(boss_x+24,boss_y+20,4);
// EDUCATIONAL: Advance the pattern step.
boss_phase++;
// EDUCATIONAL: End of the pattern.
}
// EDUCATIONAL: Precondition: ST_BOSS; runs entry, movement, firing or destruction; O(MAX_ESHOTS+MAX_PARTICLES).
static void update_boss(void){
// EDUCATIONAL: Fire interval shortens with stage and when enraged.
int interval=26-stage*2-(boss_hp*2<boss_max?6:0);
// EDUCATIONAL: The hit flash fades.
if(boss_flash)boss_flash--;
// EDUCATIONAL: Destruction: chained explosions for 75 ticks, then the next stage.
if(boss_dying){if((boss_timer&3)==0){burst(boss_x+(int)(rnd()%48),boss_y+(int)(rnd()%24),8,(boss_timer&4)?PRG32_COLOR_YELLOW:0xfd20);sfx(SFX_BOOM,200,60+(boss_timer&31),boss_x+24);}shake=4;if(++boss_timer>75){next_stage();}return;}
// EDUCATIONAL: Entry: descend to the fighting line without firing.
if(boss_entering){boss_y++;if(boss_y>=32)boss_entering=0;return;}
// EDUCATIONAL: The Moon base sways in place; other bosses bounce between the walls.
if(stage==5)boss_x=136+sine32[(frame>>2)&31]*20/63;else{boss_x+=boss_dx;if(boss_x<10||boss_x>262)boss_dx=-boss_dx;}
// EDUCATIONAL: Middle bosses also bob vertically.
if(stage>=2&&stage<5)boss_y=36+sine32[(frame>>1)&31]/8;
// EDUCATIONAL: Fire when the interval elapses.
if(++boss_timer>interval){boss_timer=0;boss_fire_pattern();}
// EDUCATIONAL: Touching the boss hurts.
if(hit(boss_x+4,boss_y+2,40,20,px+6,py+4,12,16))player_damage();
// EDUCATIONAL: End of the boss update.
}

// EDUCATIONAL: Precondition: combat input; transforms on a fresh A press with one vertical direction, moves, fires; O(MAX_SHOTS); may play SFX.
static void update_play_input(uint32_t in,uint32_t pressed){
// EDUCATIONAL: Decode the chord: A+B is Space Thunder; vertical holds the up/down bits.
int both=(in&PRG32_BTN_A)&&(in&PRG32_BTN_B),vertical=(int)(in&(PRG32_BTN_UP|PRG32_BTN_DOWN)),speed=spazer_mode?4:2;
// EDUCATIONAL: Only a NEW A press transforms, so holding A to fire while steering up or down never changes form.
if((pressed&PRG32_BTN_A)&&!both&&(vertical==PRG32_BTN_UP||vertical==PRG32_BTN_DOWN)){int mode=vertical==PRG32_BTN_UP;if(mode!=spazer_mode){spazer_mode=mode;sfx(SFX_DOCK,180,100,px);burst(px+12,py+12,6,PRG32_COLOR_CYAN);return;}}
// EDUCATIONAL: Combined flight moves 4/3 pixels per tick; the heavier Robot 2/1.
if(in&PRG32_BTN_LEFT)px-=speed;
// EDUCATIONAL: Horizontal movement is symmetric.
if(in&PRG32_BTN_RIGHT)px+=speed;
// EDUCATIONAL: Vertical speed is one pixel slower than horizontal.
if(in&PRG32_BTN_UP)py-=speed-1;
// EDUCATIONAL: Downward movement mirrors upward movement.
if(in&PRG32_BTN_DOWN)py+=speed-1;
// EDUCATIONAL: Keep the craft inside the lower combat zone.
px=clampi(px,3,293);py=clampi(py,96,174);
// EDUCATIONAL: A+B fires Space Thunder; otherwise A and B fire their own weapons.
if(both)fire_thunder();else{if(in&PRG32_BTN_A)fire_screw();if(in&PRG32_BTN_B)fire_harken();}
// EDUCATIONAL: End of input handling.
}

// EDUCATIONAL: Precondition: demo combat; computes autopilot buttons from the scene (pure function of state); O(entities).
static uint32_t demo_input(void){
// EDUCATIONAL: Aim column, nearest threat distance and the button mask under construction.
int i,target=px,best=-1000;uint32_t in=PRG32_BTN_A;
// EDUCATIONAL: Aim at the boss, or at the lowest enemy on screen.
if(state==ST_BOSS)target=boss_x+12;else for(i=0;i<MAX_ENEMIES;i++)if(enemies[i].active&&enemies[i].y>best&&enemies[i].y>HUD_H){best=enemies[i].y;target=enemies[i].x-4;}
// EDUCATIONAL: Dodge the first hostile shot about to reach the craft.
for(i=0;i<MAX_ESHOTS;i++)if(eshots[i].active&&eshots[i].y>py-50&&eshots[i].y<py+10&&eshots[i].x>px-6&&eshots[i].x<px+28){target=eshots[i].x<px+12?px+40:px-40;break;}
// EDUCATIONAL: Steer toward the target column.
if(target>px+3)in|=PRG32_BTN_RIGHT;else if(target<px-3)in|=PRG32_BTN_LEFT;
// EDUCATIONAL: Hover near a fixed height.
if(py>150)in|=PRG32_BTN_UP;
// EDUCATIONAL: Throw Harken blades regularly and Space Thunder when energy allows.
if((timer%24)<2)in|=PRG32_BTN_B;if(energy>=6&&(timer%90)==45)in|=PRG32_BTN_B;
// EDUCATIONAL: Show both transformations: release A briefly, then DOWN+A detaches and UP+A recombines.
if((timer%200)==99||(timer%200)==179){in&=~PRG32_BTN_A;}
// EDUCATIONAL: The fresh A press with a held direction performs the transformation.
if((timer%200)==100)in=PRG32_BTN_DOWN|PRG32_BTN_A;if((timer%200)==180)in=PRG32_BTN_UP|PRG32_BTN_A;
// EDUCATIONAL: Return the synthetic controller state.
return in;
// EDUCATIONAL: End of the autopilot.
}
// EDUCATIONAL: Precondition: attract demo; starts demo segment n on its stage, skipping cinematics; O(pools).
static void demo_start_segment(int n){
// EDUCATIONAL: Segments 0..4 visit stages 1..5; the last one ends in a boss duel.
demo_segment=n;reset_run();stage=n+1;start_stage_intro();begin_play();demo=1;spazer_mode=1;timer=0;
// EDUCATIONAL: Each stage starts with a different seed for variety while staying deterministic.
rng=0x56454741u+(uint32_t)n*7919u;
// EDUCATIONAL: End of segment setup.
}
// EDUCATIONAL: Precondition: demo running; returns to the logo page and real attract state; O(pools).
static void demo_stop(void){demo=0;clear_entities();state=ST_ATTRACT;attract_page=PAGE_HELP;timer=0;stage=1;}

// EDUCATIONAL: Precondition none; publishes local state, keeps the connection alive and reads peers; O(MAX_WINGMEN*peers); calls the multiplayer ABI.
static void net_update(uint32_t in){
// EDUCATIONAL: Loop indices, peer count and the local id (0 until the server confirms one).
int i,j,n;uint32_t me;prg32_player_state_t st;
// EDUCATIONAL: Nothing to do outside a joined room.
if(!net_joined)return;
// EDUCATIONAL: Pack alive/form bits, a 4-bit shot counter and the stage into 16 flag bits.
{uint32_t f=((state==ST_PLAY||state==ST_BOSS)?NF_ALIVE:0u)|(spazer_mode?NF_SPAZER:0u)|((uint32_t)(net_shots&15)<<4)|((uint32_t)stage<<8);
// EDUCATIONAL: The sprite field carries score/10 so peers can show a team score.
prg32_multiplayer_set_local_state((int16_t)px,(int16_t)py,(uint16_t)(score/10>65535?65535:score/10),(uint16_t)f);}
// EDUCATIONAL: Raw buttons are published too, for tools and future modes.
prg32_multiplayer_set_input(in&0x7fu);
// EDUCATIONAL: Let the service send and receive; it publishes about every 50 ms.
prg32_multiplayer_tick();
// EDUCATIONAL: Mark every wingman unseen before reading the current peer list.
me=prg32_multiplayer_local_player_id();for(i=0;i<MAX_WINGMEN;i++)wingmen[i].present=0;
// EDUCATIONAL: Read each peer into a wingman slot keyed by its player id.
n=prg32_multiplayer_get_peer_count();for(i=0;i<n;i++){Wingman *w=0;if(prg32_multiplayer_get_peer(i,&st)!=0||st.player_id==0||st.player_id==me)continue;
// EDUCATIONAL: Reuse the slot that already tracks this id.
for(j=0;j<MAX_WINGMEN;j++)if(wingmen[j].id==st.player_id)w=&wingmen[j];
// EDUCATIONAL: Otherwise claim a slot that is empty or long stale.
if(!w)for(j=0;j<MAX_WINGMEN;j++)if(wingmen[j].id==0||wingmen[j].stale>90){w=&wingmen[j];w->id=st.player_id;w->shots=-1;w->sx=st.x;w->sy=st.y;break;}
// EDUCATIONAL: More than three peers: the extra ones are not shown.
if(!w)continue;
// EDUCATIONAL: Store the reported position and flags.
w->x=st.x;w->y=st.y;w->flags=st.flags;w->present=1;w->stale=0;
// EDUCATIONAL: A changed shot counter means the peer fired: mirror an allied shot here if both fight in the same stage.
if(w->shots>=0&&w->shots!=((st.flags>>4)&15)&&(st.flags&NF_ALIVE)&&((st.flags>>8)&15)==(unsigned)stage&&(state==ST_PLAY||state==ST_BOSS)&&free_shots()>0)shot_add(W_ALLY,w->x+10,w->y-6,0,-8,1,30);
// EDUCATIONAL: Remember the counter for the next comparison.
w->shots=(st.flags>>4)&15;}
// EDUCATIONAL: Age absent wingmen and glide displayed positions halfway toward reports to hide network jitter.
for(i=0;i<MAX_WINGMEN;i++){Wingman *w=&wingmen[i];if(!w->present&&w->id)w->stale++;w->sx+=(w->x-w->sx)/2;w->sy+=(w->y-w->sy)/2;}
// EDUCATIONAL: End of the network step.
}
// EDUCATIONAL: Precondition none; counts wingmen currently present; O(MAX_WINGMEN).
static int wingmen_present(void){int i,n=0;for(i=0;i<MAX_WINGMEN;i++)if(wingmen[i].present)n++;return n;}
// EDUCATIONAL: Precondition: lobby entered; initialises the service once and joins the co-op room; calls the multiplayer ABI.
static void net_join(void){
// EDUCATIONAL: Forget any previous wingmen.
int i;for(i=0;i<MAX_WINGMEN;i++){wingmen[i].id=0;wingmen[i].present=0;wingmen[i].stale=0;}
// EDUCATIONAL: Initialise the client once per cartridge run.
if(!net_ready){prg32_multiplayer_init();net_ready=1;}
// EDUCATIONAL: Join only when the firmware reports a usable network; the room is named by the game signature.
net_joined=prg32_multiplayer_available()&&prg32_multiplayer_join(NET_SIGNATURE,PRG32_MP_FLAG_ENABLE)==0;
// EDUCATIONAL: End of joining.
}
// EDUCATIONAL: Precondition none; leaves the room if joined; calls the multiplayer ABI.
static void net_leave(void){if(net_joined)prg32_multiplayer_leave();net_joined=0;net_mode=0;}

// EDUCATIONAL: Implement the PRG32 initialization entry point, called once when the cartridge starts.
void grendizer_c_init(void){
// EDUCATIONAL: Start in the attract loop on the logo page.
state=ST_ATTRACT;previous_state=ST_ATTRACT;frame=timer=0;attract_page=PAGE_LOGO;stage=1;demo=0;menu_choice=0;
// EDUCATIONAL: No network until the player chooses co-op.
net_mode=net_ready=net_joined=0;
// EDUCATIONAL: Seed, stars and edge-detection history.
rng=0x4752454eu;old_input=0;init_stars();clear_entities();
// EDUCATIONAL: Read the saved high score.
hiscore=best_stage=clears=0;save_load();
// EDUCATIONAL: Keep four voices for the four-channel module so effects never cut the music.
prg32_audio_reserve_voices(PRG32_AUDIO_BUS_MUSIC,4);
// EDUCATIONAL: Balance music under effects; both buses stay audible in mono and stereo.
prg32_audio_set_bus_volume(PRG32_AUDIO_BUS_MUSIC,MUSIC_VOLUME);prg32_audio_set_bus_volume(PRG32_AUDIO_BUS_SFX,255);
// EDUCATIONAL: Start the title theme.
current_song=-2;music_play(SONG_TITLE);
// EDUCATIONAL: End of initialization.
}

// EDUCATIONAL: Precondition: attract state; advances pages, the demo, or leaves for the title on any button; O(entities).
static void update_attract(uint32_t pressed){
// EDUCATIONAL: Any action button leaves the attract loop, ending a running demo first.
if(pressed&(PRG32_BTN_A|PRG32_BTN_B|PRG32_BTN_START)){if(demo)demo_stop();state=ST_TITLE;timer=0;menu_choice=0;return;}
// EDUCATIONAL: Static pages advance on their own durations.
if(attract_page==PAGE_LOGO&&timer>180){attract_page=PAGE_STORY;timer=0;}
// EDUCATIONAL: The prologue gets ten seconds.
else if(attract_page==PAGE_STORY&&timer>300){attract_page=PAGE_DEMO;demo_start_segment(0);}
// EDUCATIONAL: Help and scores pages loop back to the logo.
else if(attract_page==PAGE_HELP&&timer>200){attract_page=PAGE_SCORES;timer=0;}
// EDUCATIONAL: The scores page closes the loop.
else if(attract_page==PAGE_SCORES&&timer>150){attract_page=PAGE_LOGO;timer=0;}
// EDUCATIONAL: End of the attract update.
}
// EDUCATIONAL: Precondition: demo running inside attract; plays combat with autopilot and switches segments; O(entities).
static void update_demo(void){
// EDUCATIONAL: Segment lengths in ticks: four short stage visits, then a long Moon segment with its boss.
int len=demo_segment==4?420:(demo_segment==0?210:180);
// EDUCATIONAL: In the last segment the boss arrives after four seconds.
if(demo_segment==4&&timer==120&&state==ST_PLAY)begin_boss();
// EDUCATIONAL: Move to the next segment, or end the demo.
if(timer>=len){if(demo_segment<4){demo_start_segment(demo_segment+1);return;}demo_stop();return;}
// EDUCATIONAL: End of the demo pacing.
}

// EDUCATIONAL: Precondition: ST_PLAY or ST_BOSS (or the demo); runs one combat tick; bounded by pool sizes.
static void update_combat(uint32_t in,uint32_t pressed){
// EDUCATIONAL: Movement, form changes and weapons.
update_play_input(in,pressed);
// EDUCATIONAL: Lunar escorts fire staggered shots without costing energy.
if(stage==5&&frame%30==0&&free_shots()>0){int escort=(frame/30)%3;shot_add(W_ALLY,72+escort*80,108,0,-7,1,35);}
// EDUCATIONAL: A detached Spazer follows the Robot and adds a supporting shot every 45 ticks.
if(!spazer_mode&&frame%45==0&&free_shots()>0)shot_add(W_ALLY,px+12,100,0,-7,1,35);
// EDUCATIONAL: Player projectiles first: they may destroy the boss.
update_shots();
// EDUCATIONAL: A stage change ends this tick before hostile updates run.
if(state!=ST_PLAY&&state!=ST_BOSS)return;
// EDUCATIONAL: Hostile projectiles may end the run.
update_eshots();if(state==ST_OVER)return;
// EDUCATIONAL: Enemies or the boss act next.
if(state==ST_PLAY)update_enemies();else update_boss();
// EDUCATIONAL: Capsules fall and may be collected.
if(state==ST_PLAY||state==ST_BOSS)update_pickups();
// EDUCATIONAL: An extra life every 30000 points, up to five.
if(score>=next_extend){next_extend+=30000;if(lives<5){lives++;sfx(SFX_POWER,230,125,px);}}
// EDUCATIONAL: The terrain scrolls faster in later stages.
stage_scroll+=1+stage/2;
// EDUCATIONAL: End of the combat tick.
}

// EDUCATIONAL: Precondition: PRG32 calls this once per frame (~30 Hz) after init; reads input, advances the state machine and selects music.
void grendizer_c_update(void){
// EDUCATIONAL: Read the portable controller once per tick.
uint32_t in=prg32_input_read();
// EDUCATIONAL: A rising edge is a bit set now but clear last tick.
uint32_t pressed=in&~old_input;
// EDUCATIONAL: Remember the buttons even while paused, so a held START cannot toggle repeatedly.
old_input=in;
// EDUCATIONAL: The network keeps running in every state, including pause, so the connection never times out.
if(net_joined)net_update(in);
// EDUCATIONAL: A paused tick changes nothing but the resume check.
if(state==ST_PAUSE){if(pressed&PRG32_BTN_START){state=previous_state;prg32_audio_set_bus_volume(PRG32_AUDIO_BUS_MUSIC,MUSIC_VOLUME);}return;}
// EDUCATIONAL: START pauses live combat (not the demo): remember the phase and mute the music bus.
if((state==ST_PLAY||state==ST_BOSS)&&!demo&&(pressed&PRG32_BTN_START)){previous_state=state;state=ST_PAUSE;prg32_audio_set_bus_volume(PRG32_AUDIO_BUS_MUSIC,0);return;}
// EDUCATIONAL: Advance clocks, stars and particles for an active tick.
frame++;timer++;update_stars();update_particles();if(shake)shake--;
// EDUCATIONAL: Cooldowns and protections count down.
if(screw_cd)screw_cd--;if(harken_cd)harken_cd--;if(thunder_cd)thunder_cd--;if(invuln)invuln--;if(shield)shield--;
// EDUCATIONAL: Attract mode: either the demo plays combat, or static pages advance.
if(state==ST_ATTRACT||(demo&&(state==ST_PLAY||state==ST_BOSS))){update_attract(pressed);if(demo&&(state==ST_PLAY||state==ST_BOSS)){update_combat(demo_input(),0);if(demo)update_demo();}else if(demo&&state==ST_TITLE){demo=0;}}
// EDUCATIONAL: Title menu: UP/DOWN choose, A or START confirms.
else if(state==ST_TITLE){if(pressed&(PRG32_BTN_UP|PRG32_BTN_DOWN))menu_choice^=1;if(pressed&(PRG32_BTN_A|PRG32_BTN_START)){if(menu_choice){state=ST_LOBBY;timer=0;net_join();}else{net_mode=0;new_game();}}else if(timer>600){state=ST_ATTRACT;attract_page=PAGE_LOGO;timer=0;}}
// EDUCATIONAL: Lobby: START launches the co-op run (solo if offline); B goes back.
else if(state==ST_LOBBY){if(pressed&(PRG32_BTN_START|PRG32_BTN_A)){net_mode=net_joined;new_game();}else if(pressed&PRG32_BTN_B){net_leave();state=ST_TITLE;timer=0;}}
// EDUCATIONAL: Takeoff lasts 180 ticks, then the first mission card.
else if(state==ST_LAUNCH){if(timer>=180)start_stage_intro();}
// EDUCATIONAL: Special Cosmo lasts 240 ticks; the epilogue 300.
else if(state==ST_COSMO||state==ST_ENDING){if(state==ST_COSMO&&timer>=240)start_stage_intro();else if(state==ST_ENDING&&timer>=300){state=ST_WIN;timer=0;save_store(1);}}
// EDUCATIONAL: Mission cards last four seconds; stages 2..4 dock first. A button skips the card.
else if(state==ST_STAGE_INTRO){if(timer>120||(timer>20&&(pressed&(PRG32_BTN_A|PRG32_BTN_START)))){if(stage>=2&&stage<5)begin_transform();else begin_play();}}
// EDUCATIONAL: Docking completes before combat.
else if(state==ST_TRANSFORM){if(timer>120)begin_play();}
// EDUCATIONAL: Terminal screens wait two seconds, then any action returns to the title.
else if(state==ST_OVER||state==ST_WIN){if(timer>60&&(pressed&(PRG32_BTN_A|PRG32_BTN_B|PRG32_BTN_START))){net_leave();state=ST_TITLE;timer=0;}}
// EDUCATIONAL: Live combat.
else if(state==ST_PLAY||state==ST_BOSS)update_combat(in,pressed);
// EDUCATIONAL: Finally, make the music match the (possibly new) phase.
music_play(song_for_state());
// EDUCATIONAL: End of the frame transaction.
}

// EDUCATIONAL: One RGB565 scratch buffer holds the largest 48x24 frame; reused for every draw, never allocated.
static uint16_t sprite_pixels[48*24];
// EDUCATIONAL: Precondition: valid atlas offset and size; decodes palette indices and draws with white as transparent; O(w*h).
static void sprite_draw(int x,int y,int w,int h,unsigned int offset){
// EDUCATIONAL: The atlas base plus an integer offset is computed at run time, so no pointer needs relocation.
const uint8_t *src=sprite_atlas+offset;int i;
// EDUCATIONAL: Expand one byte per pixel to the RGB565 value the portable sprite call expects.
for(i=0;i<w*h;i++)sprite_pixels[i]=sprite_palette[src[i]];
// EDUCATIONAL: Draw synchronously; the camera offset adds screen shake.
prg32_sprite_draw_frame(x+cam_x,y+cam_y,w,h,sprite_pixels,0,0xffff);
// EDUCATIONAL: End of sprite drawing.
}
// EDUCATIONAL: Precondition as sprite_draw; draws the silhouette in one bright colour for a hit flash; O(w*h).
static void sprite_flash(int x,int y,int w,int h,unsigned int offset){
// EDUCATIONAL: Same source as a normal draw.
const uint8_t *src=sprite_atlas+offset;int i;
// EDUCATIONAL: Opaque pixels become light grey 0xe71c: not the 0xffff transparency key, and it maps to a neutral entry of the PRG32 6x6x6 colour cube.
for(i=0;i<w*h;i++)sprite_pixels[i]=sprite_palette[src[i]]==0xffff?0xffff:0xe71c;
// EDUCATIONAL: Draw the flash frame.
prg32_sprite_draw_frame(x+cam_x,y+cam_y,w,h,sprite_pixels,0,0xffff);
// EDUCATIONAL: End of the flash draw.
}
// EDUCATIONAL: Precondition none; draws stars, faster ones brighter and longer; O(MAX_STARS).
static void stars_draw(void){int i;for(i=0;i<MAX_STARS;i++)prg32_gfx_rect(stars[i].x,stars[i].y,1,stars[i].s,(uint16_t)(stars[i].s==3?PRG32_COLOR_WHITE:(stars[i].s==2?0xad55:0x632c)));}
// EDUCATIONAL: Precondition: centre and radius; fills a disc with one rectangle per row; O(r) rows, integer square root by search.
static void disc(int cx,int cy,int r,uint16_t c){int dy,w;for(dy=-r;dy<=r;dy++){w=0;while((w+1)*(w+1)+dy*dy<=r*r)w++;wrect(cx-w,cy+dy,w*2+1,1,c);}}
// EDUCATIONAL: Precondition: stage 1..5; paints its eight-band gradient between y0 and y1; O(8).
static void gradient(int y0,int y1){int i,h=(y1-y0+7)/8;for(i=0;i<8;i++)wrect(0,y0+i*h,SW,h,gradients[stage-1][i]);}

// EDUCATIONAL: Precondition: stage 1; dawn over the ranch and the Space Science Lab, with a rushing pseudo-3D field; O(SW/16).
static void bg_earth(void){
// EDUCATIONAL: x walks columns, k stripes, t stripe depth.
int x,k,t,y;
// EDUCATIONAL: Dawn sky gradient down to the horizon at y=120.
gradient(HUD_H,120);
// EDUCATIONAL: A low sun behind the hills.
disc(250,112,14,0xfe8a);
// EDUCATIONAL: Distant ridge from the fixed height table.
for(x=0;x<21;x++)wrect(x*16,120-ridge[x],16,ridge[x],0x3a2b);
// EDUCATIONAL: The Space Science Lab: a domed observatory on the left ridge.
wrect(40,92,40,28,0x8c71);disc(60,92,14,0xbdf7);wrect(58,74,4,8,0x8c71);
// EDUCATIONAL: Green fields from the horizon to the bottom.
wrect(0,120,SW,80,0x2b45);
// EDUCATIONAL: Furrows rush toward the viewer: depth t squared gives perspective spacing.
for(k=0;k<8;k++){t=(k*32+stage_scroll*3)&255;y=120+t*t/820;wrect(0,y,SW,1+t/70,0x1a84);}
// EDUCATIONAL: Fence posts grow as they approach.
for(k=0;k<4;k++){t=(k*64+stage_scroll*3)&255;y=120+t*t/820;wrect(12,y,2+t/64,4+t/16,0x6a69);wrect(SW-14-t/64,y,2+t/64,4+t/16,0x6a69);}
// EDUCATIONAL: End of the Earth background.
}
// EDUCATIONAL: Precondition: stage 2; bright sky with two cloud layers moving at different speeds (parallax); O(clouds).
static void bg_sky(void){
// EDUCATIONAL: k indexes clouds, y their scrolled position.
int k,y;
// EDUCATIONAL: Full-height sky gradient.
gradient(HUD_H,SH);
// EDUCATIONAL: Far, slow, pale clouds.
for(k=0;k<5;k++){y=((k*47+stage_scroll)%240)-20;wrect((k*71)%300,y,46,6,0xbe9f);wrect((k*71)%300+8,y-4,26,4,0xbe9f);}
// EDUCATIONAL: Near, fast, white clouds with grey undersides.
for(k=0;k<4;k++){y=((k*67+stage_scroll*3)%260)-30;wrect((k*97+30)%290,y,70,12,PRG32_COLOR_WHITE);wrect((k*97+44)%290,y-8,40,8,PRG32_COLOR_WHITE);wrect((k*97+30)%290,y+12,70,3,0xb5b6);}
// EDUCATIONAL: End of the sky background.
}
// EDUCATIONAL: Precondition: stage 3; underwater light shafts, swaying kelp, rising bubbles and a rocky floor; O(columns).
static void bg_sea(void){
// EDUCATIONAL: k indexes features, s a sine sample.
int k,y,s;
// EDUCATIONAL: Teal-to-abyss gradient.
gradient(HUD_H,SH);
// EDUCATIONAL: Slanted light shafts that drift slowly.
for(k=0;k<5;k++){s=sine32[((frame>>3)+k*6)&31]/8;wrect(20+k*64+s,HUD_H,10,110,0x0476);wrect(24+k*64+s,HUD_H,3,150,0x04f8);}
// EDUCATIONAL: Kelp: stacked segments whose x follows a travelling sine wave.
for(k=0;k<9;k++){for(y=0;y<6;y++){s=sine32[((frame>>2)+y*3+k*5)&31]/16;wrect(8+k*38+s,190-y*9,4,9,0x1c64);}}
// EDUCATIONAL: Bubbles rise against the scroll.
for(k=0;k<10;k++){y=SH-((k*37+stage_scroll*2)%190);wrect((k*53+sine32[(y>>3)&31]/16+400)%SW,y,2+(k&1),2+(k&1),0x9f3e);}
// EDUCATIONAL: Rocks on the sea floor.
for(k=0;k<11;k++)wrect(k*32,192-(k*7)%9,30,10,0x1105);
// EDUCATIONAL: End of the sea background.
}
// EDUCATIONAL: Precondition: stage 4; a tunnel with scrolling strata, jagged walls, crystals and lava glow; O(rows).
static void bg_tunnel(void){
// EDUCATIONAL: y walks wall rows, w a wall width.
int y,w,k;
// EDUCATIONAL: Earth-tone gradient.
gradient(HUD_H,SH);
// EDUCATIONAL: Rock strata bands scroll down to show the drill's forward motion.
for(k=0;k<7;k++){y=HUD_H+((k*31+stage_scroll*2)%190);wrect(0,y,SW,3,0x5203);}
// EDUCATIONAL: Jagged side walls: width from the ridge table indexed by scrolled row.
for(y=HUD_H;y<SH;y+=8){w=10+ridge[((y+stage_scroll*2)>>3)%21]/2;wrect(0,y,w,8,0x30e2);wrect(SW-w,y,w,8,0x30e2);wrect(w,y,2,8,0x6a24);wrect(SW-w-2,y,2,8,0x6a24);}
// EDUCATIONAL: Glowing crystals embedded in the walls.
for(k=0;k<4;k++){y=HUD_H+((k*53+stage_scroll*2)%180);wrect(14,y,4,6,0x87ff);wrect(SW-18,y+30,4,6,0xf81f);}
// EDUCATIONAL: A pulsing lava glow at the bottom edge.
wrect(0,194,SW,6,(frame&8)?0xf9a0:0xfa60);
// EDUCATIONAL: End of the tunnel background.
}
// EDUCATIONAL: Precondition: stage 5; deep space, the distant Earth and a cratered lunar surface; O(stars+craters).
static void bg_moon(void){
// EDUCATIONAL: k indexes craters, y their scrolled position.
int k,y;
// EDUCATIONAL: Near-black space gradient and three-speed stars.
gradient(HUD_H,SH);stars_draw();
// EDUCATIONAL: The Earth, blue with green continents, hangs in the black sky.
disc(270,52,18,0x32d5);disc(264,46,6,0x2c45);disc(278,58,5,0x2c45);
// EDUCATIONAL: The lunar surface along the bottom.
wrect(0,168,SW,32,0x7493);wrect(0,166,SW,2,0xa554);
// EDUCATIONAL: Craters slide across the surface.
for(k=0;k<6;k++){y=168+(k*5)%20;wrect((k*61+stage_scroll)%340-20,y,18,4,0x52aa);wrect((k*61+stage_scroll)%340-18,y,14,1,0x31a6);}
// EDUCATIONAL: End of the Moon background.
}
// EDUCATIONAL: Precondition: stage 1..5; draws that stage's background; O(background features).
static void terrain_draw(void){if(stage==1)bg_earth();else if(stage==2)bg_sky();else if(stage==3)bg_sea();else if(stage==4)bg_tunnel();else bg_moon();}

// EDUCATIONAL: Precondition: stage 2..5; returns the atlas offset of the support craft for this stage (no pointer table).
static unsigned int support_sprite(void){if(stage==2)return SPR_DOUBLE_SPAZER;if(stage==3)return SPR_MARINE_SPAZER;if(stage==4)return SPR_DRILL_SPAZER;return SPR_ALL_SPAZERS;}
// EDUCATIONAL: Precondition: initialised player; draws the current form and the shield ring; O(sprite pixels).
static void player_draw(void){
// EDUCATIONAL: The robot alternates two walking frames.
if(!spazer_mode)sprite_draw(px,py,24,24,((frame>>3)%3==0)?SPR_GRENDIZER_1:SPR_GRENDIZER_0);
// EDUCATIONAL: Earth and Moon show the classic combined Spazer.
else if(stage==1||stage==5)sprite_draw(px-4,py,32,24,SPR_GRENDIZER_SPAZER);
// EDUCATIONAL: Other stages show Grendizer riding the stage's support craft.
else{sprite_draw(px-4,py,32,24,support_sprite());sprite_draw(px,py-5,24,24,SPR_GRENDIZER_0);}
// EDUCATIONAL: The shield is a flashing frame that warns before expiring.
if(shield&&(shield>60||(frame&4))){wrect(px-6,py-8,36,2,PRG32_COLOR_CYAN);wrect(px-6,py+26,36,2,PRG32_COLOR_CYAN);wrect(px-6,py-8,2,36,PRG32_COLOR_CYAN);wrect(px+28,py-8,2,36,PRG32_COLOR_CYAN);}
// EDUCATIONAL: End of the player draw.
}
// EDUCATIONAL: Precondition: active enemy; picks its family's two-frame animation, flashing white when hit; O(256).
static void enemy_draw(const Enemy *e){
// EDUCATIONAL: Frame offsets are integers selected by branches, never loaded from a pointer table.
unsigned int s;int an=(frame>>3)&1;
// EDUCATIONAL: Family 4 is the Minifo saucer.
if(e->kind==4)s=an?SPR_SAUCER_1:SPR_SAUCER_0;
// EDUCATIONAL: Families 0..3 are the robot classes.
else if(e->kind==0)s=an?SPR_ENEMY0_1:SPR_ENEMY0_0;else if(e->kind==1)s=an?SPR_ENEMY1_1:SPR_ENEMY1_0;else if(e->kind==2)s=an?SPR_ENEMY2_1:SPR_ENEMY2_0;else s=an?SPR_ENEMY3_1:SPR_ENEMY3_0;
// EDUCATIONAL: Draw the hit flash or the normal frame.
if(e->flash)sprite_flash(e->x,e->y,16,16,s);else sprite_draw(e->x,e->y,16,16,s);
// EDUCATIONAL: End of the enemy draw.
}
// EDUCATIONAL: Precondition: ST_BOSS; draws the stage's boss sprite with flash and destruction flicker; O(1152).
static void boss_draw(void){
// EDUCATIONAL: Choose the two-frame animation for this stage.
unsigned int s;int an=(frame>>3)&1;
// EDUCATIONAL: One branch per boss keeps the selection relocation-free.
if(stage==1)s=an?SPR_BOSS0_1:SPR_BOSS0_0;else if(stage==2)s=an?SPR_BOSS1_1:SPR_BOSS1_0;else if(stage==3)s=an?SPR_BOSS2_1:SPR_BOSS2_0;else if(stage==4)s=an?SPR_BOSS3_1:SPR_BOSS3_0;else s=an?SPR_BOSS4_1:SPR_BOSS4_0;
// EDUCATIONAL: A dying boss flickers before it disappears.
if(boss_dying&&(frame&2))return;
// EDUCATIONAL: Hit flash or normal frame.
if(boss_flash)sprite_flash(boss_x,boss_y,48,24,s);else sprite_draw(boss_x,boss_y,48,24,s);
// EDUCATIONAL: End of the boss draw.
}
// EDUCATIONAL: Precondition none; draws player, ally and hostile projectiles, sparks and capsules; O(pool sizes).
static void shots_draw(void){
// EDUCATIONAL: One index reused across pools.
int i;
// EDUCATIONAL: Player and ally projectiles, one look per weapon.
for(i=0;i<MAX_SHOTS;i++)if(shots[i].active){Shot *s=&shots[i];
// EDUCATIONAL: Screw Crusher: a yellow bolt with a spinning white bar.
if(s->kind==W_SCREW){wrect(s->x,s->y,4,8,PRG32_COLOR_YELLOW);wrect(s->x-2+((frame>>1)&1)*2,s->y+2,6,2,PRG32_COLOR_WHITE);}
// EDUCATIONAL: Harken: a cyan blade with a white edge.
else if(s->kind==W_HARKEN){wrect(s->x,s->y,7,2,PRG32_COLOR_CYAN);wrect(s->x+2,s->y-2,3,6,PRG32_COLOR_WHITE);}
// EDUCATIONAL: Space Thunder: a bright head and a beam back to the top of the playfield.
else if(s->kind==W_THUNDER){wrect(s->x,s->y,6,10,PRG32_COLOR_CYAN);wrect(s->x+2,HUD_H,2,s->y-HUD_H,(uint16_t)((frame&1)?PRG32_COLOR_YELLOW:PRG32_COLOR_WHITE));}
// EDUCATIONAL: Allied shots are green.
else{wrect(s->x,s->y,3,7,0x07e8);wrect(s->x+1,s->y,1,7,PRG32_COLOR_WHITE);}}
// EDUCATIONAL: Hostile shots: red pellets, magenta drifters, orange aimed shots.
for(i=0;i<MAX_ESHOTS;i++)if(eshots[i].active){uint16_t c=eshots[i].kind==1?PRG32_COLOR_MAGENTA:(eshots[i].kind==2?0xfc00:PRG32_COLOR_RED);wrect(eshots[i].x,eshots[i].y,4,6,c);wrect(eshots[i].x+1,eshots[i].y+1,2,3,PRG32_COLOR_WHITE);}
// EDUCATIONAL: Sparks shrink as they age.
for(i=0;i<MAX_PARTICLES;i++)if(particles[i].life){int sz=particles[i].life>8?3:2;wrect(particles[i].x,particles[i].y,sz,sz,(uint16_t)particles[i].color);}
// EDUCATIONAL: Capsules: a coloured case with its letter.
for(i=0;i<MAX_PICKUPS;i++)if(pickups[i].active){uint16_t c=pickups[i].kind==PK_ENERGY?PRG32_COLOR_CYAN:(pickups[i].kind==PK_POWER?0xfd20:PRG32_COLOR_GREEN);wrect(pickups[i].x-1,pickups[i].y-1,12,12,(uint16_t)((frame&4)?PRG32_COLOR_WHITE:c));prg32_gfx_text8(pickups[i].x+2+cam_x,pickups[i].y+2+cam_y,pickups[i].kind==PK_ENERGY?"E":(pickups[i].kind==PK_POWER?"P":"S"),PRG32_COLOR_BLACK,c);}
// EDUCATIONAL: End of projectile drawing.
}
// EDUCATIONAL: Precondition: co-op combat; draws each present wingman fighting in this stage with its pilot tag; O(MAX_WINGMEN).
static void wingmen_draw(void){
// EDUCATIONAL: i indexes wingman slots; each slot keeps one pilot identity.
int i;
// EDUCATIONAL: Visit every slot.
for(i=0;i<MAX_WINGMEN;i++){Wingman *w=&wingmen[i];
// EDUCATIONAL: Only peers alive in the same stage share this sky.
if(!w->present||!(w->flags&NF_ALIVE)||((w->flags>>8)&15)!=stage)continue;
// EDUCATIONAL: Koji, Hikaru and Maria fly their own Spazers.
sprite_draw(w->sx-4,w->sy,32,24,i==0?SPR_DOUBLE_SPAZER:(i==1?SPR_MARINE_SPAZER:SPR_DRILL_SPAZER));
// EDUCATIONAL: A name tag identifies each human wingman.
prg32_gfx_text8(w->sx-4+cam_x,w->sy-10+cam_y,pilot_names[i],0x07e8,PRG32_COLOR_BLACK);}
// EDUCATIONAL: End of the wingman draw.
}
// EDUCATIONAL: Precondition: combat; draws score, high score, lives, energy, power and stage in the top bar; O(1).
static void hud_draw(void){
// EDUCATIONAL: Scratch strings for numbers; i draws small icons.
char n[12];int i;
// EDUCATIONAL: Dark panel with a bright rule.
prg32_gfx_rect(0,0,SW,HUD_H,0x0806);prg32_gfx_rect(0,HUD_H-1,SW,1,0x3a7f);
// EDUCATIONAL: Six-digit score.
num_pad((unsigned)score,6,n);prg32_gfx_text8(2,5,n,PRG32_COLOR_WHITE,0x0806);
// EDUCATIONAL: High score, at least the current score.
prg32_gfx_text8(58,5,"HI",0xfd20,0x0806);num_pad((unsigned)(score>hiscore?score:hiscore),6,n);prg32_gfx_text8(76,5,n,0xfd20,0x0806);
// EDUCATIONAL: Lives as small red pips.
for(i=0;i<lives&&i<5;i++)prg32_gfx_rect(132+i*7,6,5,6,PRG32_COLOR_RED);
// EDUCATIONAL: Energy as nine segments; three are needed for Space Thunder.
for(i=0;i<9;i++)prg32_gfx_rect(172+i*5,5,4,8,(uint16_t)(i<energy?(energy>=3?PRG32_COLOR_CYAN:0x4208):0x2104));
// EDUCATIONAL: Power level as orange pips.
for(i=0;i<3;i++)prg32_gfx_rect(220+i*5,5,4,8,(uint16_t)(i<=power?0xfd20:0x2104));
// EDUCATIONAL: Stage number, or the wingmen count in co-op.
if(net_mode){prg32_gfx_text8(240,5,"WING",0x07e8,0x0806);num((unsigned)wingmen_present(),n);prg32_gfx_text8(276,5,n,0x07e8,0x0806);}
// EDUCATIONAL: Solo play shows the stage instead.
prg32_gfx_text8(292,5,"S",PRG32_COLOR_WHITE,0x0806);num((unsigned)stage,n);prg32_gfx_text8(302,5,n,PRG32_COLOR_YELLOW,0x0806);
// EDUCATIONAL: End of the HUD.
}
// EDUCATIONAL: Precondition: combat or pause; composes the full combat scene back to front; O(entities).
static void combat_draw(void){
// EDUCATIONAL: i indexes enemies and escorts; n holds boss text.
int i;
// EDUCATIONAL: Background first.
terrain_draw();
// EDUCATIONAL: The boss and its health bar, or the enemy wave.
if(state==ST_BOSS||(state==ST_PAUSE&&previous_state==ST_BOSS)){boss_draw();prg32_gfx_text8(4,22,boss_names[stage-1],PRG32_COLOR_RED,PRG32_COLOR_BLACK);prg32_gfx_rect(170,24,(boss_hp>0?boss_hp:0)*140/boss_max,4,PRG32_COLOR_MAGENTA);
// EDUCATIONAL: The flashing warning during the boss entry.
if(boss_entering&&(frame&8))text_cb(90,"WARNING",PRG32_COLOR_RED,PRG32_COLOR_BLACK);}
// EDUCATIONAL: Normal waves.
else for(i=0;i<MAX_ENEMIES;i++)if(enemies[i].active)enemy_draw(&enemies[i]);
// EDUCATIONAL: A detached Spazer flies above the Robot.
if(!spazer_mode)sprite_draw(px-4,88+sine32[(frame>>1)&31]/12,32,24,(stage==1||stage==5)?SPR_SOLO_SPAZER:support_sprite());
// EDUCATIONAL: The Moon keeps three escorts in formation.
if(stage==5){sprite_draw(56,110,32,24,SPR_DOUBLE_SPAZER);sprite_draw(136,104,32,24,SPR_MARINE_SPAZER);sprite_draw(216,110,32,24,SPR_DRILL_SPAZER);}
// EDUCATIONAL: Network wingmen.
if(net_mode)wingmen_draw();
// EDUCATIONAL: The player blinks while protected after a hit.
if(!invuln||((invuln>>2)&1)==0)player_draw();
// EDUCATIONAL: Projectiles, sparks and capsules on top.
shots_draw();
// EDUCATIONAL: The HUD covers anything that strayed into the top bar.
hud_draw();
// EDUCATIONAL: Demo and pause overlays.
if(demo&&(frame&16))text_cb(186,"DEMO PLAY - PRESS START",PRG32_COLOR_YELLOW,PRG32_COLOR_BLACK);
// EDUCATIONAL: The pause box sits over the frozen scene.
if(state==ST_PAUSE){prg32_gfx_rect(96,82,128,34,PRG32_COLOR_BLACK);prg32_gfx_rect(96,82,128,1,PRG32_COLOR_YELLOW);text_c(94,"PAUSE",PRG32_COLOR_YELLOW);text_c(104,"START TO RESUME",PRG32_COLOR_WHITE);}
// EDUCATIONAL: End of the combat scene.
}

// EDUCATIONAL: Precondition: ST_LAUNCH; the hidden base under the waterfall opens and Grendizer takes off; O(SW/8).
static void launch_draw(void){
// EDUCATIONAL: x walks mountain columns, h their height, y the craft altitude, door the opening.
int x,h,y=140-(timer>45?(timer-45):0),door=timer<45?timer/2:22;
// EDUCATIONAL: Night sky and a stepped mountain.
prg32_gfx_rect(0,0,SW,SH,0x1129);stars_draw();for(x=0;x<SW;x+=8){h=100-(x>160?x-160:160-x)/2;prg32_gfx_rect(x,170-h,8,h,0x2948);}
// EDUCATIONAL: The waterfall with animated streaks hides the hangar.
prg32_gfx_rect(144,78,32,100,0x6f5e);for(x=0;x<4;x++)prg32_gfx_rect(147+x*8,78+((timer*4+x*13)%90),2,10,PRG32_COLOR_WHITE);
// EDUCATIONAL: Hangar mouth and grass.
prg32_gfx_rect(136,130,48,36,0x0842);prg32_gfx_rect(0,178,SW,22,0x2b45);
// EDUCATIONAL: Exhaust flame once the craft lifts.
if(timer>45)prg32_gfx_rect(155,y+22,10,8+(timer&7),PRG32_COLOR_YELLOW);
// EDUCATIONAL: The craft, then the two door leaves sliding apart.
sprite_draw(144,y,32,24,SPR_GRENDIZER_SPAZER);prg32_gfx_rect(136,130,24-door,36,0x7493);prg32_gfx_rect(160+door,130,24-door,36,0x7493);
// EDUCATIONAL: Caption.
text_cb(14,"SPACE SCIENCE LAB",PRG32_COLOR_CYAN,0x1129);text_cb(26,"GRENDIZER, GO!",PRG32_COLOR_YELLOW,0x1129);
// EDUCATIONAL: End of the launch scene.
}
// EDUCATIONAL: Precondition: ST_COSMO or ST_ENDING; animates the Special Cosmo assembly or the flight home; O(sprites).
static void cinematic_draw(void){
// EDUCATIONAL: d closes the gap between craft; y is the departing altitude.
int d=timer<120?120-timer:0,y=timer>120?100-(timer-120):100;
// EDUCATIONAL: Stars and the destination: the Moon while leaving, the Earth when returning.
prg32_gfx_clear(PRG32_COLOR_BLACK);stars_draw();disc(160,42,14,(uint16_t)(state==ST_COSMO?0x7493:0x32d5));
// EDUCATIONAL: Special Cosmo: three Spazers converge, then fly to the Moon.
if(state==ST_COSMO){text_c(8,"SPECIAL COSMO",PRG32_COLOR_YELLOW);if(timer<120){sprite_draw(144-d,100,32,24,SPR_DOUBLE_SPAZER);sprite_draw(144+d,100,32,24,SPR_MARINE_SPAZER);sprite_draw(144,100+d/2,32,24,SPR_DRILL_SPAZER);}else{sprite_draw(144,y,32,24,SPR_ALL_SPAZERS);prg32_gfx_rect(156,y+24,8,8+(timer&7),PRG32_COLOR_YELLOW);}text_c(170,"KOJI - HIKARU - MARIA",PRG32_COLOR_CYAN);text_c(182,"LAUNCH TO THE MOON",PRG32_COLOR_WHITE);}
// EDUCATIONAL: Epilogue: the base burns while Grendizer and the escorts fly home.
else{int i;text_c(8,"THE SKULL MOON BASE FALLS",PRG32_COLOR_YELLOW);prg32_gfx_rect(0,165,SW,35,0x7493);for(i=0;i<6;i++)prg32_gfx_rect(104+i*18,160-(timer+i*7)%30,8+(timer&7),8,PRG32_COLOR_YELLOW);sprite_draw(144,y,32,24,SPR_GRENDIZER_SPAZER);sprite_draw(100,y+24,32,24,SPR_DOUBLE_SPAZER);sprite_draw(188,y+24,32,24,SPR_MARINE_SPAZER);sprite_draw(144,y+48,32,24,SPR_DRILL_SPAZER);if(timer>150){text_cb(186,"DUKE FLEED RETURNS HOME",PRG32_COLOR_CYAN,0x7493);}}
// EDUCATIONAL: End of the cinematic.
}
// EDUCATIONAL: Precondition: ST_STAGE_INTRO; shows the mission card with three lore lines and the controls reminder; O(1).
static void stage_intro_draw(void){
// EDUCATIONAL: Number buffer for the stage index.
char n[12];
// EDUCATIONAL: The stage scenery behind a dark card.
terrain_draw();prg32_gfx_rect(24,48,272,112,PRG32_COLOR_BLACK);prg32_gfx_rect(24,48,272,1,PRG32_COLOR_YELLOW);prg32_gfx_rect(24,159,272,1,PRG32_COLOR_YELLOW);
// EDUCATIONAL: "STAGE n" heading.
prg32_gfx_text8(124,56,"STAGE",PRG32_COLOR_YELLOW,PRG32_COLOR_BLACK);num((unsigned)stage,n);prg32_gfx_text8(176,56,n,PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);
// EDUCATIONAL: Mission name and its lore lines.
text_c(72,mission_names[stage-1],PRG32_COLOR_CYAN);text_c(92,lore[stage-1][0],PRG32_COLOR_WHITE);text_c(104,lore[stage-1][1],PRG32_COLOR_WHITE);text_c(116,lore[stage-1][2],PRG32_COLOR_YELLOW);
// EDUCATIONAL: Controls reminder for transformations.
text_c(140,"DOWN+A ROBOT   UP+A SPAZER",0x8410);
// EDUCATIONAL: End of the mission card.
}
// EDUCATIONAL: Precondition: ST_TRANSFORM; Grendizer descends onto the stage's Spazer; O(sprites).
static void transform_draw(void){terrain_draw();text_c(40,mission_names[stage-1],PRG32_COLOR_YELLOW);sprite_draw(144,90,32,24,support_sprite());sprite_draw(148,26+(timer<64?timer:64),24,24,SPR_GRENDIZER_0);if(timer>96)text_c(134,"DOCKING COMPLETE",PRG32_COLOR_CYAN);}
// EDUCATIONAL: Precondition: title or attract logo; draws the logo, hero and, on the title, the mode menu; O(1).
static void title_draw(int menu){
// EDUCATIONAL: Number buffer for the high score.
char n[12];
// EDUCATIONAL: Stars and a big double-printed title for a bold look.
stars_draw();prg32_gfx_text8(113,25,"VEGA ASSAULT",0x7805,PRG32_COLOR_BLACK);prg32_gfx_text8(112,24,"VEGA ASSAULT",PRG32_COLOR_YELLOW,PRG32_COLOR_BLACK);text_c(36,"A GRENDIZER FAN TRIBUTE",0xfd20);
// EDUCATIONAL: The hero in combined flight.
sprite_draw(144,56,32,24,SPR_GRENDIZER_SPAZER);
// EDUCATIONAL: The menu with a cursor, or the blinking prompt on the attract page.
if(menu){prg32_gfx_text8(104,104,menu_choice?"  1 PLAYER":"> 1 PLAYER",menu_choice?0x8410:PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(104,118,menu_choice?"> NET CO-OP":"  NET CO-OP",menu_choice?PRG32_COLOR_WHITE:0x8410,PRG32_COLOR_BLACK);text_c(140,"UP/DOWN SELECT  START GO",PRG32_COLOR_CYAN);}
// EDUCATIONAL: Attract prompt.
else if(frame&16)text_c(120,"PRESS START",PRG32_COLOR_WHITE);
// EDUCATIONAL: High score line.
prg32_gfx_text8(104,160,"HI-SCORE",0xfd20,PRG32_COLOR_BLACK);num_pad((unsigned)hiscore,6,n);prg32_gfx_text8(176,160,n,PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);
// EDUCATIONAL: The unofficial-tribute notice.
text_c(186,"UNOFFICIAL FAN GAME - PRG32",0x8410);
// EDUCATIONAL: End of the title.
}
// EDUCATIONAL: Precondition: attract story page; reveals the prologue two characters per tick; O(lines*chars).
static void story_draw(void){
// EDUCATIONAL: line index, characters left to reveal, and a copy buffer for partial lines.
int i,j,left=timer*2;char buf[34];
// EDUCATIONAL: Stars, Planet Fleed (left) and the Earth (right).
stars_draw();disc(40,40,12,0xb2c5);disc(280,40,12,0x32d5);text_c(26,"THE STORY SO FAR",PRG32_COLOR_YELLOW);
// EDUCATIONAL: Copy as many characters of each line as the clock allows.
for(i=0;i<8;i++){for(j=0;j<33&&prologue[i][j]&&left>0;j++,left--)buf[j]=prologue[i][j];buf[j]=0;prg32_gfx_text8(28,64+i*14,buf,PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);}
// EDUCATIONAL: End of the prologue.
}
// EDUCATIONAL: Precondition: attract help page; controls, weapons and the enemy file; O(1).
static void help_draw(void){
// EDUCATIONAL: Heading and controls.
text_c(10,"HOW TO PLAY",PRG32_COLOR_YELLOW);prg32_gfx_text8(24,28,"A SCREW CRUSHER  B DOUBLE HARKEN",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(24,40,"A+B SPACE THUNDER (3 ENERGY)",PRG32_COLOR_CYAN,PRG32_COLOR_BLACK);prg32_gfx_text8(24,52,"DOWN+A ROBOT  UP+A SPAZER",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);
// EDUCATIONAL: Capsules.
prg32_gfx_text8(24,70,"CAPSULES: E ENERGY P POWER S SHIELD",0xfd20,PRG32_COLOR_BLACK);
// EDUCATIONAL: Enemy file with the five families.
text_c(94,"ENEMY FILE",PRG32_COLOR_RED);sprite_draw(36,112,16,16,SPR_ENEMY0_0);sprite_draw(92,112,16,16,SPR_ENEMY1_0);sprite_draw(148,112,16,16,SPR_ENEMY2_0);sprite_draw(204,112,16,16,SPR_ENEMY3_0);sprite_draw(260,112,16,16,SPR_SAUCER_0);
// EDUCATIONAL: Family names under the sprites.
prg32_gfx_text8(24,134,"BLADE",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(76,134,"CRAWLER",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(140,134,"BEAST",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(192,134,"GUNNER",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(248,134,"MINIFO",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);
// EDUCATIONAL: Co-op hint.
text_c(162,"NET CO-OP: KOJI, HIKARU AND",0x07e8);text_c(174,"MARIA JOIN AS HUMAN WINGMEN",0x07e8);
// EDUCATIONAL: End of the help page.
}
// EDUCATIONAL: Precondition: attract scores page; shows the saved records; O(1).
static void scores_draw(void){char n[12];text_c(40,"VEGA ASSAULT RECORDS",PRG32_COLOR_YELLOW);prg32_gfx_text8(80,80,"HI-SCORE",0xfd20,PRG32_COLOR_BLACK);num_pad((unsigned)hiscore,6,n);prg32_gfx_text8(184,80,n,PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(80,100,"BEST STAGE",0xfd20,PRG32_COLOR_BLACK);num((unsigned)best_stage,n);prg32_gfx_text8(184,100,n,PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);prg32_gfx_text8(80,120,"CLEARS",0xfd20,PRG32_COLOR_BLACK);num((unsigned)clears,n);prg32_gfx_text8(184,120,n,PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);text_c(160,"SAVED ON THIS CONSOLE",0x8410);}
// EDUCATIONAL: Precondition: ST_LOBBY; shows the connection status and the wingmen who joined; O(MAX_WINGMEN).
static void lobby_draw(void){
// EDUCATIONAL: i indexes wingmen; n holds the local id.
int i;char n[12];
// EDUCATIONAL: Heading and status line.
stars_draw();text_c(20,"NET CO-OP HANGAR",PRG32_COLOR_YELLOW);text_c(40,net_joined?"LINKED TO THE SQUADRON":"NO MULTIPLAYER SERVER",(uint16_t)(net_joined?0x07e8:PRG32_COLOR_RED));
// EDUCATIONAL: The local id confirms the server accepted this console.
if(net_joined){prg32_gfx_text8(88,56,"PILOT ID",0x8410,PRG32_COLOR_BLACK);num(prg32_multiplayer_local_player_id(),n);prg32_gfx_text8(160,56,n,PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);}
// EDUCATIONAL: The host is always Duke Fleed in Grendizer.
sprite_draw(36,76,32,24,SPR_GRENDIZER_SPAZER);prg32_gfx_text8(76,84,"YOU: DUKE FLEED",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);
// EDUCATIONAL: One row per wingman slot.
for(i=0;i<MAX_WINGMEN;i++){prg32_gfx_text8(76,108+i*18,pilot_names[i],(uint16_t)(wingmen[i].present?0x07e8:0x4208),PRG32_COLOR_BLACK);prg32_gfx_text8(140,108+i*18,wingmen[i].present?"READY":"WAITING",(uint16_t)(wingmen[i].present?PRG32_COLOR_WHITE:0x4208),PRG32_COLOR_BLACK);}
// EDUCATIONAL: Controls.
text_c(170,net_joined?"START LAUNCH   B BACK":"START PLAY SOLO   B BACK",PRG32_COLOR_CYAN);
// EDUCATIONAL: End of the lobby.
}
// EDUCATIONAL: Precondition: terminal state; shows defeat or victory with score and record; O(1).
static void result_draw(int won){
// EDUCATIONAL: Number buffer.
char n[12];
// EDUCATIONAL: Victory keeps the Moon scenery with the burning base; defeat is a plain screen.
if(won){terrain_draw();text_c(40,"EARTH IS SAFE",PRG32_COLOR_CYAN);sprite_draw(144,70,32,24,SPR_ALL_SPAZERS);text_c(104,"THANK YOU, DUKE FLEED",PRG32_COLOR_WHITE);}else{stars_draw();text_c(70,"GAME OVER",PRG32_COLOR_RED);text_c(90,"VEGA'S ARMY ADVANCES...",0x8410);}
// EDUCATIONAL: Score and record lines.
prg32_gfx_text8(104,130,"SCORE",PRG32_COLOR_WHITE,PRG32_COLOR_BLACK);num_pad((unsigned)score,6,n);prg32_gfx_text8(160,130,n,PRG32_COLOR_YELLOW,PRG32_COLOR_BLACK);if(score>=hiscore&&score>0)text_c(144,"NEW RECORD!",(uint16_t)((frame&8)?PRG32_COLOR_YELLOW:0xfd20));
// EDUCATIONAL: Prompt once input is accepted.
if(timer>60)text_c(170,"PRESS START",PRG32_COLOR_WHITE);
// EDUCATIONAL: End of the result screen.
}

// EDUCATIONAL: Implement the PRG32 draw entry point: render the current state without changing gameplay.
void grendizer_c_draw(void){
// EDUCATIONAL: Screen shake becomes a small alternating camera offset.
cam_x=shake?((shake&1)?2:-2):0;cam_y=shake?((shake&2)?1:-1):0;
// EDUCATIONAL: Combat scenes paint every pixel themselves, so they skip the clear.
if(state==ST_PLAY||state==ST_BOSS||state==ST_PAUSE){combat_draw();return;}
// EDUCATIONAL: Other scenes start from black.
cam_x=cam_y=0;prg32_gfx_clear(PRG32_COLOR_BLACK);
// EDUCATIONAL: Attract pages.
if(state==ST_ATTRACT){if(attract_page==PAGE_STORY)story_draw();else if(attract_page==PAGE_HELP)help_draw();else if(attract_page==PAGE_SCORES)scores_draw();else title_draw(0);}
// EDUCATIONAL: Title menu.
else if(state==ST_TITLE)title_draw(1);
// EDUCATIONAL: Co-op lobby.
else if(state==ST_LOBBY)lobby_draw();
// EDUCATIONAL: Cinematics.
else if(state==ST_LAUNCH)launch_draw();else if(state==ST_COSMO||state==ST_ENDING)cinematic_draw();
// EDUCATIONAL: Mission card and docking.
else if(state==ST_STAGE_INTRO)stage_intro_draw();else if(state==ST_TRANSFORM)transform_draw();
// EDUCATIONAL: Terminal screens.
else if(state==ST_OVER)result_draw(0);else if(state==ST_WIN)result_draw(1);
// EDUCATIONAL: End of the frame's drawing.
}
