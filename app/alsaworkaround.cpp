#include "alsaworkaround.h"

#if defined(Q_OS_LINUX) || defined(Q_OS_FREEBSD)
#include <alsa/asoundlib.h>

extern "C" Q_DECL_EXPORT int snd_pcm_drain(snd_pcm_t *pcm)
{
    // PipeWire ALSA plugin (pipewire-alsa) hangs indefinitely in snd_pcm_drain() when the
    // audio processing thread stops and the PCM handle is cleaned up during device reopening.
    // Calling snd_pcm_drop() immediately stops the PCM stream and discards pending frames
    // without deadlocking the main thread.
    return snd_pcm_drop(pcm);
}
#endif
