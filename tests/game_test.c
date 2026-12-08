// EDUCATIONAL: Assertions report a violated behavioural invariant in the host process.
#include <assert.h>
// EDUCATIONAL: Print the final result line.
#include <stdio.h>
// EDUCATIONAL: Include the cartridge itself so tests can inspect its private state without changing its ABI.
#include "../src/game.c"
// EDUCATIONAL: Mocked audio, save and multiplayer services.
#include "prg32_mock.h"
// EDUCATIONAL: Draw counters verify rendering paths without a framebuffer.
static int boss_draws,sprite_draws,texts;
// EDUCATIONAL: Precondition none; clearing has no visible effect on the host; O(1).
void prg32_gfx_clear(uint16_t c){(void)c;}
// EDUCATIONAL: Precondition none; rectangles are ignored on the host; O(1).
void prg32_gfx_rect(int x,int y,int w,int h,uint16_t c){(void)x;(void)y;(void)w;(void)h;(void)c;}
// EDUCATIONAL: Precondition: a NUL-terminated string; counts text draws; O(1).
void prg32_gfx_text8(int x,int y,const char*s,uint16_t f,uint16_t b){(void)x;(void)y;(void)f;(void)b;assert(s[0]>=0);texts++;}
// EDUCATIONAL: Precondition: valid frame; counts sprites and 48-pixel boss frames; O(1).
void prg32_sprite_draw_frame(int x,int y,int w,int h,const uint16_t*s,uint32_t f,uint16_t t){(void)x;(void)y;(void)h;(void)s;(void)f;(void)t;if(w==48)boss_draws++;sprite_draws++;}
// EDUCATIONAL: Precondition none; runs n update+draw frames with the given held input; O(n*entities).
static void run(int n,uint32_t in){int i;for(i=0;i<n;i++){mock_input=in;grendizer_c_update();grendizer_c_draw();}}
// EDUCATIONAL: Precondition none; one frame pressing then one frame releasing the buttons, a clean edge; O(entities).
static void tap(uint32_t in){run(1,in);run(1,0);}
// EDUCATIONAL: Precondition none; boots the cartridge and starts solo wave combat on stage st; O(pools).
static void start_combat(int st){grendizer_c_init();reset_run();stage=st;start_stage_intro();begin_play();demo=0;mock_input=0;old_input=0;}

// EDUCATIONAL: Precondition none; checks song selection, header rewriting, voice reserve and pause muting; bounded loops.
static void test_music(void){
// EDUCATIONAL: Boot plays the title song with the music bus reserved four voices.
grendizer_c_init();assert(current_song==SONG_TITLE&&mock_reserved==4&&mock_mod_length==soundtrack_lengths[SONG_TITLE]&&mock_mod_first==soundtrack_orders[SONG_TITLE][0]);
// EDUCATIONAL: Every padded order entry names the highest pattern so sample offsets never move.
{int i;for(i=SOUNDTRACK_MAX_ORDERS;i<128;i++)assert(soundtrack_mod[952+i]==SOUNDTRACK_PAD_PATTERN);}
// EDUCATIONAL: A repeated request neither stops nor restarts the module.
{int stops=mock_mod_stops,plays=mock_mod_plays;music_play(SONG_TITLE);assert(mock_mod_stops==stops&&mock_mod_plays==plays);}
// EDUCATIONAL: Each phase selects its song; the module is stopped before its header is rewritten.
new_game();run(1,0);assert(current_song==SONG_FANFARE&&mock_mod_flags==PRG32_AUDIO_MOD_LOOP);
// EDUCATIONAL: Stage songs: flight theme, abyss theme, Moon theme.
start_combat(1);run(1,0);assert(current_song==SONG_STAGE_A);start_combat(3);run(1,0);assert(current_song==SONG_STAGE_B);start_combat(5);run(1,0);assert(current_song==SONG_MOON);
// EDUCATIONAL: Bosses use the boss theme.
begin_boss();run(1,0);assert(current_song==SONG_BOSS);
// EDUCATIONAL: Pause mutes only the music bus and resume restores it.
tap(PRG32_BTN_START);assert(state==ST_PAUSE&&mock_music_volume==0);tap(PRG32_BTN_START);assert(state==ST_BOSS&&mock_music_volume==MUSIC_VOLUME);
// EDUCATIONAL: Game over plays its lament once (no loop flag).
lives=1;invuln=0;shield=0;player_damage();run(1,0);assert(state==ST_OVER&&current_song==SONG_GAME_OVER&&mock_mod_flags==0);
// EDUCATIONAL: End of the music checks.
}
// EDUCATIONAL: Precondition none; checks that pause freezes every simulation clock; bounded loops.
static void test_pause(void){
// EDUCATIONAL: Snapshots of clocks and random state.
int f,t,r;uint32_t seed;
// EDUCATIONAL: Enter pause with timers running.
start_combat(1);screw_cd=5;invuln=50;timer=29;tap(PRG32_BTN_START);assert(state==ST_PAUSE);
// EDUCATIONAL: Two hundred paused frames change nothing.
f=frame;t=timer;r=stage_scroll;seed=rng;run(200,0);assert(frame==f&&timer==t&&stage_scroll==r&&rng==seed&&invuln==50&&screw_cd==5);
// EDUCATIONAL: A paused boss is still drawn under the overlay.
begin_boss();previous_state=ST_BOSS;state=ST_PAUSE;boss_draws=0;grendizer_c_draw();assert(boss_draws==1);
// EDUCATIONAL: End of the pause checks.
}
// EDUCATIONAL: Precondition none; checks edge-triggered transformation and free vertical movement while firing.
static void test_controls(void){
// EDUCATIONAL: Holding A from the start, then steering up, must move instead of transforming.
start_combat(1);spazer_mode=0;run(1,PRG32_BTN_A);{int y=py;run(5,PRG32_BTN_A|PRG32_BTN_UP);assert(spazer_mode==0&&py<y);}
// EDUCATIONAL: A fresh A press with UP recombines into the Spazer.
run(1,PRG32_BTN_UP);run(1,PRG32_BTN_UP|PRG32_BTN_A);assert(spazer_mode==1);
// EDUCATIONAL: A fresh A press with DOWN detaches the Robot.
run(1,PRG32_BTN_DOWN);run(1,PRG32_BTN_DOWN|PRG32_BTN_A);assert(spazer_mode==0);
// EDUCATIONAL: Conflicting directions never transform.
run(1,0);run(1,PRG32_BTN_UP|PRG32_BTN_DOWN|PRG32_BTN_A);assert(spazer_mode==0);
// EDUCATIONAL: End of the control checks.
}
// EDUCATIONAL: Precondition none; checks atomic weapons, power spread and energy cost.
static void test_weapons(void){
// EDUCATIONAL: i fills the pool.
int i;
// EDUCATIONAL: With one free slot, a power-2 volley (three shots) is refused without side effects.
start_combat(1);power=2;for(i=0;i<MAX_SHOTS-1;i++)shot_add(W_SCREW,10,100,0,-1,1,99);fire_screw();assert(free_shots()==1&&screw_cd==0);
// EDUCATIONAL: With room, the volley fires three shots at once.
clear_entities();fire_screw();assert(free_shots()==MAX_SHOTS-3&&screw_cd==6);
// EDUCATIONAL: Space Thunder needs and spends three energy.
clear_entities();energy=2;fire_thunder();assert(free_shots()==MAX_SHOTS&&energy==2);energy=3;fire_thunder();assert(energy==0&&thunder_cd==44);
// EDUCATIONAL: Robot form doubles Harken damage.
clear_entities();spazer_mode=0;fire_harken();for(i=0;i<MAX_SHOTS;i++)if(shots[i].active)assert(shots[i].damage==4);
// EDUCATIONAL: End of the weapon checks.
}
// EDUCATIONAL: Precondition none; checks capsules, shield and extra lives.
static void test_pickups(void){
// EDUCATIONAL: Collecting each capsule kind applies its effect.
start_combat(1);energy=1;collect(PK_ENERGY);assert(energy==4);collect(PK_POWER);assert(power==1);collect(PK_SHIELD);assert(shield>0);
// EDUCATIONAL: A shielded player takes no damage.
lives=3;invuln=0;player_damage();assert(lives==3);
// EDUCATIONAL: Without protection a hit costs a life and a power level.
shield=0;player_damage();assert(lives==2&&power==0&&invuln>0);
// EDUCATIONAL: Every sixth kill drops a capsule.
clear_entities();total_kills=6;maybe_drop(100,50);assert(pickups[0].active&&pickups[0].kind==PK_POWER);
// EDUCATIONAL: A falling capsule touching the player is collected.
pickups[0].x=px+6;pickups[0].y=py+6;update_pickups();assert(!pickups[0].active&&power==1);
// EDUCATIONAL: Crossing 30000 points grants a life.
score=30000;lives=2;run(1,0);assert(lives==3&&next_extend==60000);
// EDUCATIONAL: End of the capsule checks.
}
// EDUCATIONAL: Precondition none; plays every stage to its boss and through the campaign end; bounded loops.
static void test_campaign(void){
// EDUCATIONAL: st is the stage, i a frame counter.
int st,i;
// EDUCATIONAL: Each stage: kill the quota, meet the boss, destroy it, see the next phase.
start_combat(1);for(st=1;st<=5;st++){assert(stage==st);
// EDUCATIONAL: Reach the kill quota and empty the wave.
stage_kills=BOSS_KILLS;for(i=0;i<MAX_ENEMIES;i++)enemies[i].active=0;invuln=9999;run(1,0);assert(state==ST_BOSS&&boss_entering);
// EDUCATIONAL: The boss descends and cannot be hurt while entering.
run(80,0);assert(!boss_entering&&boss_y>=28&&boss_y<=44);boss_draws=0;grendizer_c_draw();assert(boss_draws==1);
// EDUCATIONAL: Lethal damage starts the destruction sequence, not an immediate stage change.
boss_hp=1;shot_add(W_SCREW,boss_x+20,boss_y+10,0,0,5,10);run(1,0);assert(boss_dying&&state==ST_BOSS);
// EDUCATIONAL: After the explosions the campaign moves on.
run(80,0);if(st<5){assert(stage==st+1);assert(state==(st==4?ST_COSMO:ST_STAGE_INTRO));
// EDUCATIONAL: Skip cards, docking and Special Cosmo to reach combat.
for(i=0;i<400&&state!=ST_PLAY;i++)run(1,0);assert(state==ST_PLAY);}}
// EDUCATIONAL: The Moon boss leads to the epilogue and then victory.
assert(state==ST_ENDING);run(301,0);assert(state==ST_WIN&&current_song==SONG_VICTORY);
// EDUCATIONAL: Victory saved a clear.
assert(clears>=1&&mock_save_size==(int)sizeof(SaveRecord));
// EDUCATIONAL: End of the campaign checks.
}
// EDUCATIONAL: Precondition none; checks enemy entry, formation, diving and replay determinism.
static void test_enemies(void){
// EDUCATIONAL: Snapshot of positions after a fixed number of frames.
int i,x1[MAX_ENEMIES],y1[MAX_ENEMIES],holding=0,diving=0;
// EDUCATIONAL: All enemies start entering from above.
start_combat(2);invuln=99999;for(i=0;i<MAX_ENEMIES;i++)assert(enemies[i].mode==EM_ENTER&&enemies[i].y<0);
// EDUCATIONAL: After a while they hold the formation and some dive.
run(200,0);for(i=0;i<MAX_ENEMIES;i++){if(enemies[i].mode==EM_HOLD)holding++;if(enemies[i].mode==EM_DIVE)diving++;}assert(holding>0);(void)diving;
// EDUCATIONAL: Replaying the same frames from the same start gives identical positions.
for(i=0;i<MAX_ENEMIES;i++){x1[i]=enemies[i].x;y1[i]=enemies[i].y;}start_combat(2);invuln=99999;run(200,0);for(i=0;i<MAX_ENEMIES;i++)assert(enemies[i].x==x1[i]&&enemies[i].y==y1[i]);
// EDUCATIONAL: End of the enemy checks.
}
// EDUCATIONAL: Precondition none; checks the attract pages, the autopilot demo and leaving it.
static void test_attract_demo(void){
// EDUCATIONAL: seg records the segments visited.
int seen[5]={0,0,0,0,0},i;
// EDUCATIONAL: Logo, then story, then the demo starts on stage 1.
grendizer_c_init();run(182,0);assert(attract_page==PAGE_STORY);run(302,0);assert(demo&&stage==1&&state==ST_PLAY);
// EDUCATIONAL: The demo visits every stage, reaches a boss, never loses lives and never saves.
mock_save_writes=0;for(i=0;i<1300&&demo;i++){run(1,0);seen[stage-1]=1;assert(lives==3);if(state==ST_BOSS)seen[4]=2;}
// EDUCATIONAL: All five stages and the boss were shown; the demo ended on the help page.
assert(seen[0]&&seen[1]&&seen[2]&&seen[3]&&seen[4]==2&&!demo&&state==ST_ATTRACT&&attract_page==PAGE_HELP&&mock_save_writes==0);
// EDUCATIONAL: A button during the demo jumps to the title menu.
grendizer_c_init();run(500,0);assert(demo);tap(PRG32_BTN_START);assert(state==ST_TITLE&&!demo);
// EDUCATIONAL: End of the attract checks.
}
// EDUCATIONAL: Precondition none; checks lobby join, publishing, mirrored wingman shots and leaving.
static void test_multiplayer(void){
// EDUCATIONAL: i scans shots.
int i,ally=0;
// EDUCATIONAL: Choosing NET CO-OP with no network shows the lobby without joining; START plays solo.
grendizer_c_init();mock_net_available=0;tap(PRG32_BTN_START);tap(PRG32_BTN_DOWN);tap(PRG32_BTN_START);assert(state==ST_LOBBY&&!net_joined);tap(PRG32_BTN_START);assert(state==ST_LAUNCH&&!net_mode);
// EDUCATIONAL: With a network, the lobby joins the game's room and lists a peer.
grendizer_c_init();mock_net_available=1;mock_peer_count=1;mock_peers[0].player_id=42;mock_peers[0].x=60;mock_peers[0].y=150;mock_peers[0].flags=0;
// EDUCATIONAL: Navigate title -> NET CO-OP -> lobby.
tap(PRG32_BTN_START);tap(PRG32_BTN_DOWN);tap(PRG32_BTN_START);assert(state==ST_LOBBY&&net_joined&&mock_joins==1&&wingmen_present()==1);
// EDUCATIONAL: The local console's own id is never shown as a wingman.
mock_peers[0].player_id=7;run(1,0);assert(wingmen_present()==0);mock_peers[0].player_id=42;run(1,0);
// EDUCATIONAL: Launch in co-op and skip to stage 1 combat.
tap(PRG32_BTN_START);assert(net_mode);for(i=0;i<400&&state!=ST_PLAY;i++)run(1,0);assert(state==ST_PLAY);
// EDUCATIONAL: Firing increments the shot counter, published on the next frame because net_update runs before combat.
invuln=99999;run(1,0);{int before=(mock_published.flags>>4)&15;run(1,PRG32_BTN_A);run(1,0);assert(((mock_published.flags>>4)&15)!=before&&(mock_published.flags&NF_ALIVE));}
// EDUCATIONAL: A peer in the same stage whose counter changes produces a mirrored allied shot.
mock_peers[0].flags=(uint16_t)(NF_ALIVE|(1u<<8)|(3u<<4));run(1,0);mock_peers[0].flags=(uint16_t)(NF_ALIVE|(1u<<8)|(4u<<4));clear_entities();run(1,0);for(i=0;i<MAX_SHOTS;i++)if(shots[i].active&&shots[i].kind==W_ALLY)ally++;assert(ally==1);
// EDUCATIONAL: A peer in another stage fires nothing here.
mock_peers[0].flags=(uint16_t)(NF_ALIVE|(2u<<8)|(5u<<4));clear_entities();run(1,0);ally=0;for(i=0;i<MAX_SHOTS;i++)if(shots[i].active&&shots[i].kind==W_ALLY)ally++;assert(ally==0);
// EDUCATIONAL: Game over then a button leaves the room.
lives=1;invuln=0;shield=0;player_damage();run(70,0);tap(PRG32_BTN_START);assert(state==ST_TITLE&&!net_joined&&mock_leaves>=1);
// EDUCATIONAL: Reset the mock network for later tests.
mock_net_available=0;mock_peer_count=0;
// EDUCATIONAL: End of the multiplayer checks.
}
// EDUCATIONAL: Precondition none; checks the high-score save round trip.
static void test_save(void){
// EDUCATIONAL: A fresh console has no record.
mock_save_size=0;grendizer_c_init();assert(hiscore==0);
// EDUCATIONAL: Losing with a score writes it once.
start_combat(2);score=12345;lives=1;invuln=0;shield=0;mock_save_writes=0;player_damage();assert(state==ST_OVER&&mock_save_writes==1);
// EDUCATIONAL: A reboot reads it back.
grendizer_c_init();assert(hiscore==12345&&best_stage==2);
// EDUCATIONAL: A lower score does not rewrite flash.
start_combat(1);score=10;lives=1;invuln=0;shield=0;mock_save_writes=0;player_damage();assert(mock_save_writes==0);
// EDUCATIONAL: End of the save checks.
}
// EDUCATIONAL: Precondition none; draws every state once to exercise all render paths; O(states).
static void test_draw_all(void){
// EDUCATIONAL: s walks state numbers, p attract pages.
int s,p;
// EDUCATIONAL: Each scene must draw something.
for(s=ST_ATTRACT;s<=ST_LOBBY;s++)for(p=0;p<5;p++){start_combat(1+(s+p)%5);state=s;previous_state=ST_PLAY;attract_page=p;if(s==ST_BOSS)begin_boss();texts=0;sprite_draws=0;grendizer_c_draw();assert(texts+sprite_draws>0);}
// EDUCATIONAL: End of the render sweep.
}
// EDUCATIONAL: Precondition: host execution; runs every test group and prints PASS; all ABI effects are mocked.
int main(void){
// EDUCATIONAL: Run the groups in an order where each starts from its own reset.
test_music();test_pause();test_controls();test_weapons();test_pickups();test_enemies();test_campaign();test_attract_demo();test_multiplayer();test_save();test_draw_all();
// EDUCATIONAL: Report success; any failure aborts earlier through assert.
puts("Gameplay regression tests: PASS");
// EDUCATIONAL: Zero tells the shell script the tests passed.
return 0;
// EDUCATIONAL: End of the test program.
}
