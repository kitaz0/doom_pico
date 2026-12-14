from pathlib import Path
import sys, re
source, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
s=(source/'i_system.c').read_text()
s='#include "board.h"\n'+s
s=s.replace('return system(ZENITY_BINARY " --help >/dev/null 2>&1") == 0;', 'return 0;')
s=s.replace('result = system(errorboxpath);', 'result = 0;')
s=s.replace('exit(-1);', 'board_fatal(msgbuf);')
(output/'i_system.c').write_text(s)
s=(source/'r_plane.c').read_text()
s=re.sub(r'visplane_t\s+visplanes\[MAXVISPLANES\];', 'visplane_t *visplanes;',s)
s=re.sub(r'short\s+openings\[MAXOPENINGS\];', 'short *openings;',s)
s=s.replace('  // Doh!', '  visplanes = Z_Malloc(sizeof(*visplanes) * MAXVISPLANES, PU_STATIC, NULL);\n  memset(visplanes, 0, sizeof(*visplanes) * MAXVISPLANES);\n  openings = Z_Malloc(sizeof(*openings) * MAXOPENINGS, PU_STATIC, NULL);\n  memset(openings, 0, sizeof(*openings) * MAXOPENINGS);')
(output/'r_plane.c').write_text(s)
