// EDUCATIONAL: Host-side stand-ins for the portable PRG32 audio, save and multiplayer services used by src/game.c.
#pragma once
// EDUCATIONAL: memcpy copies save records and peer states like the firmware would.
#include <string.h>
// EDUCATIONAL: Scripted controller bits returned to the cartridge on the next update.
static uint32_t mock_input;
// EDUCATIONAL: Counters let tests observe sound effects and music without audio hardware.
static int mock_sfx, mock_mod_plays, mock_mod_stops, mock_mod_flags, mock_music_volume=255, mock_reserved;
// EDUCATIONAL: Snapshot of the module header at the last mod_play: song length and the first order entry.
static int mock_mod_length, mock_mod_first;
// EDUCATIONAL: In-memory save slot 0 so save and load can be checked round trip.
static unsigned char mock_save[64];
// EDUCATIONAL: Bytes stored in the mock slot (0 means empty) and the number of writes.
static int mock_save_size, mock_save_writes;
// EDUCATIONAL: Multiplayer world: whether a network exists, joins, ticks and up to three scripted peers.
static int mock_net_available, mock_joins, mock_leaves, mock_ticks, mock_peer_count;
// EDUCATIONAL: Scripted remote players returned by prg32_multiplayer_get_peer.
static prg32_player_state_t mock_peers[3];
// EDUCATIONAL: Last state the cartridge published.
static prg32_player_state_t mock_published;
// EDUCATIONAL: Precondition none; returns scripted buttons; O(1).
uint32_t prg32_input_read(void){return mock_input;}
// EDUCATIONAL: Precondition: valid pan; counts one effect and checks the mono-safe pan range; O(1).
int prg32_audio_play_sample_pan(uint16_t s,uint8_t v,uint16_t p,int8_t pan){(void)s;(void)v;(void)p;if(pan<-56||pan>56)return -99;mock_sfx++;return 0;}
// EDUCATIONAL: Precondition: module pointer; records the order-list header the cartridge prepared; O(1).
int prg32_audio_mod_play(const uint8_t *m,uint32_t size,uint8_t flags){(void)size;mock_mod_plays++;mock_mod_flags=flags;mock_mod_length=m[950];mock_mod_first=m[952];return 0;}
// EDUCATIONAL: Precondition none; counts stops, which must precede every header rewrite; O(1).
void prg32_audio_mod_stop(void){mock_mod_stops++;}
// EDUCATIONAL: Precondition none; records the music-bus reserve; O(1).
int prg32_audio_reserve_voices(uint8_t bus,uint8_t count){if(bus==PRG32_AUDIO_BUS_MUSIC)mock_reserved=count;return 0;}
// EDUCATIONAL: Precondition none; records the music bus volume (pause mutes it); O(1).
void prg32_audio_set_bus_volume(uint8_t bus,uint8_t volume){if(bus==PRG32_AUDIO_BUS_MUSIC)mock_music_volume=volume;}
// EDUCATIONAL: Precondition: buffer; returns the stored record or a not-found error; O(size).
int prg32_save_read(uint32_t slot,void *buffer,uint32_t capacity){if(slot||!mock_save_size)return PRG32_SAVE_ERR_NOT_FOUND;if(capacity<(uint32_t)mock_save_size)return PRG32_SAVE_ERR_TOO_SMALL;memcpy(buffer,mock_save,(size_t)mock_save_size);return mock_save_size;}
// EDUCATIONAL: Precondition: record; stores it in the mock slot; O(size).
int prg32_save_write(uint32_t slot,uint32_t schema,const void *data,uint32_t size){(void)schema;if(slot||size>sizeof mock_save)return PRG32_SAVE_ERR_INVALID;memcpy(mock_save,data,size);mock_save_size=(int)size;mock_save_writes++;return 0;}
// EDUCATIONAL: Precondition none; the mock service needs no setup; O(1).
void prg32_multiplayer_init(void){}
// EDUCATIONAL: Precondition none; reports the scripted network availability; O(1).
bool prg32_multiplayer_available(void){return mock_net_available!=0;}
// EDUCATIONAL: Precondition: signature; counts joins and requires the game's room name; O(1).
int prg32_multiplayer_join(const char *sig,uint32_t flags){(void)flags;if(strcmp(sig,"vega-assault-coop-2"))return -1;mock_joins++;return 0;}
// EDUCATIONAL: Precondition none; counts leaves; O(1).
int prg32_multiplayer_leave(void){mock_leaves++;return 0;}
// EDUCATIONAL: Precondition none; counts service ticks; O(1).
void prg32_multiplayer_tick(void){mock_ticks++;}
// EDUCATIONAL: Precondition none; the mock server assigned id 7 to this console; O(1).
uint32_t prg32_multiplayer_local_player_id(void){return 7u;}
// EDUCATIONAL: Precondition none; stores the published position and flags; O(1).
int prg32_multiplayer_set_local_state(int16_t x,int16_t y,uint16_t sprite,uint16_t flags){mock_published.x=x;mock_published.y=y;mock_published.sprite=sprite;mock_published.flags=flags;return 0;}
// EDUCATIONAL: Precondition none; stores the published buttons; O(1).
int prg32_multiplayer_set_input(uint32_t input){mock_published.input=input;return 0;}
// EDUCATIONAL: Precondition none; number of scripted peers; O(1).
int prg32_multiplayer_get_peer_count(void){return mock_peer_count;}
// EDUCATIONAL: Precondition: index in range; copies one scripted peer; O(1).
int prg32_multiplayer_get_peer(int index,prg32_player_state_t *out){if(index<0||index>=mock_peer_count)return -1;*out=mock_peers[index];return 0;}
