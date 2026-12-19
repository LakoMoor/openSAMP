#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void SampAudioStream_Play(const char *url, float x, float y, float z, float distance, bool usePos);
void SampAudioStream_Stop(void);
void SampAudioStream_UpdateListener(float px, float py, float pz);
void SampAudioStream_Shutdown(void);

#ifdef __cplusplus
}
#endif
