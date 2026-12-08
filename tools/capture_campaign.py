#!/usr/bin/env python3
"""Render labeled campaign fixtures using actual game code and the PRG32 renderer.

Fixtures select scenes directly for visual QA; they are not playthrough evidence.
"""
import io
import os
from pathlib import Path
import subprocess
from PIL import Image, ImageDraw
from capture_screen import ROOT, FRAMEWORK, renderer_source


def main():
    out = ROOT / 'build/campaign-capture'
    out.mkdir(parents=True, exist_ok=True)
    (out / 'capture_renderer.h').write_text(renderer_source())
    source = (ROOT / 'tests/capture_game.c').read_text().split('int main(void){')[0]
    source = source.replace('../src/game.c', str(ROOT / 'src/game.c'))
    source += '''
#include <stdlib.h>
int main(int argc,char **argv){
int scene=argc>1?atoi(argv[1]):0;grendizer_c_init();
if(scene==0){attract_page=PAGE_LOGO;timer=90;}
else if(scene==1){attract_page=PAGE_STORY;timer=260;}
else if(scene==2){state=ST_TITLE;timer=10;}
else if(scene==3){mock_net_available=1;mock_peer_count=1;mock_peers[0].player_id=42;mock_peers[0].x=120;mock_peers[0].y=150;state=ST_LOBBY;net_join();net_update(0);}
else if(scene==4){new_game();timer=90;}
else if(scene<10){new_game();stage=scene-4;start_stage_intro();begin_play();for(int i=0;i<150;i++){mock_input=(i&1)?PRG32_BTN_A:0;grendizer_c_update();}}
else if(scene<13){new_game();stage=scene-8;start_stage_intro();begin_transform();timer=80;}
else if(scene==13){new_game();stage=5;state=ST_COSMO;timer=150;}
else if(scene<19){new_game();stage=scene-13;start_stage_intro();begin_play();begin_boss();invuln=9999;for(int i=0;i<90;i++){mock_input=(i&1)?PRG32_BTN_A:0;grendizer_c_update();}}
else if(scene==19){new_game();stage=5;state=ST_ENDING;timer=150;}
else{new_game();stage=5;state=ST_WIN;timer=40;}
grendizer_c_draw();printf("P6\\n320 200\\n255\\n");
for(int y=0;y<200;y++)for(int x=0;x<320;x++){
uint16_t p=g_fb[(y+PRG32_VIEWPORT_Y)*320+x];
putchar(((p>>11)&31)*255/31);putchar(((p>>5)&63)*255/63);putchar((p&31)*255/31);
}
return ferror(stdout)?1:0;
}
'''
    source = '\n'.join('// EDUCATIONAL: Host-only campaign fixture exercises the actual portable renderer.\n'+line
                       if line.strip() and not line.lstrip().startswith('//') else line
                       for line in source.splitlines())
    cfile = out / 'capture.c'
    cfile.write_text(source)
    executable = out / 'capture'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-Wall', '-Wextra', '-Werror',
                    '-fsanitize=address,undefined', '-I', str(out), '-I', str(ROOT / 'tests'),
                    '-I', str(FRAMEWORK / 'components/prg32/include'),
                    '-I', str(FRAMEWORK / 'components/prg32_audio/include'),
                    str(cfile), '-o', str(executable)], check=True)
    names = ['Attract logo', 'Prologue', 'Title menu', 'Co-op lobby', 'Hangar launch',
             'Stage 1 Earth', 'Stage 2 sky (Double Spazer)', 'Stage 3 sea (Marine Spazer)',
             'Stage 4 tunnel (Drill Spazer)', 'Stage 5 Moon (Lunar escorts)',
             'Double docking', 'Marine docking', 'Drill docking', 'Special Cosmo',
             'Stage 1 boss', 'Stage 2 boss', 'Stage 3 boss', 'Stage 4 borer', 'Skull Moon base', 'Flight home', 'Victory']
    sheet = Image.new('RGB', (640, 2420), '#101827')
    draw = ImageDraw.Draw(sheet)
    for scene, name in enumerate(names):
        screen = Image.open(io.BytesIO(subprocess.check_output([str(executable), str(scene)])))
        screen.save(out / f'{scene}.png')
        x, y = (scene % 2)*320, (scene // 2)*220
        sheet.paste(screen, (x, y+20))
        draw.text((x+8, y+4), name, fill='white')
    target = ROOT / 'assets/campaign-scenes.png'
    sheet.save(target)
    print(target)


if __name__ == '__main__':
    main()
