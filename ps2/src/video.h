// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// MPEG-2 video: streamed, decoded by the IPU; the frames follow the time they are given (that of the sound).
#pragma once
#include <tamtypes.h>

int video_presente(const char *nom);
int video_ouvrir(const char *nom);  // 0: missing or unreadable
int video_avancer(s32 t);           // t in 1/100000 s, once per field; 0: finished
const u8 *video_image(void);        // new frame to copy to the GS, otherwise NULL
void video_revenir(void);           // the memory of the GS was used for something else: video_image gives the last frame again
void video_fermer(void);

typedef struct { u32 decodage, sautees, attentes; } MesuresVideo;  // cycles of the longest one; frames not shown; late reads
extern MesuresVideo video_mesures;
