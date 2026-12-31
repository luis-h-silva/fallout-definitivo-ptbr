#include "audio_engine.h"

#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <mutex>

#include <SDL.h>

#include "plib/gnw/debug.h"

namespace fallout {

#define AUDIO_ENGINE_SOUND_BUFFERS 8

struct AudioEngineSoundBuffer {
    bool active;
    unsigned int size;
    int bitsPerSample;
    int channels;
    int rate;
    void* data;
    int volume;
    bool playing;
    bool looping;
    unsigned int pos;
    SDL_AudioStream* stream;
    std::recursive_mutex mutex;
};

extern bool GNW95_isActive;

static bool soundBufferIsValid(int soundBufferIndex);
static void audioEngineMixin(void* userData, Uint8* stream, int length);

static SDL_AudioSpec gAudioEngineSpec;
static SDL_AudioDeviceID gAudioEngineDeviceId = -1;
static AudioEngineSoundBuffer gAudioEngineSoundBuffers[AUDIO_ENGINE_SOUND_BUFFERS];

// PT-BR: numbers for the log, see `audioEngineLogStatus`.
static std::atomic<int> gAudioEngineCallbacks(0);
static std::atomic<int> gAudioEnginePeak(0);

// There are sound devices, but none of them works.
static bool gAudioEngineIsSilent = false;

static bool audioEngineIsInitialized()
{
    return gAudioEngineDeviceId != -1;
}

static bool soundBufferIsValid(int soundBufferIndex)
{
    return soundBufferIndex >= 0 && soundBufferIndex < AUDIO_ENGINE_SOUND_BUFFERS;
}

static void audioEngineMixin(void* userData, Uint8* stream, int length)
{
    memset(stream, gAudioEngineSpec.silence, length);

    for (int index = 0; index < AUDIO_ENGINE_SOUND_BUFFERS; index++) {
        AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[index]);
        std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

        if (soundBuffer->active && soundBuffer->playing) {
            int srcFrameSize = soundBuffer->bitsPerSample / 8 * soundBuffer->channels;

            unsigned char buffer[1024];
            int pos = 0;
            while (pos < length) {
                int remaining = length - pos;
                if (remaining > sizeof(buffer)) {
                    remaining = sizeof(buffer);
                }

                // TODO: Make something better than frame-by-frame convertion.
                SDL_AudioStreamPut(soundBuffer->stream, (unsigned char*)soundBuffer->data + soundBuffer->pos, srcFrameSize);
                soundBuffer->pos += srcFrameSize;

                int bytesRead = SDL_AudioStreamGet(soundBuffer->stream, buffer, remaining);
                if (bytesRead == -1) {
                    break;
                }

                SDL_MixAudioFormat(stream + pos, buffer, gAudioEngineSpec.format, bytesRead, soundBuffer->volume);

                if (soundBuffer->pos >= soundBuffer->size) {
                    if (soundBuffer->looping) {
                        soundBuffer->pos %= soundBuffer->size;
                    } else {
                        soundBuffer->playing = false;
                        break;
                    }
                }

                pos += bytesRead;
            }
        }
    }

    int peak = gAudioEnginePeak;
    const Sint16* samples = (const Sint16*)stream;
    for (int index = 0; index < length / 2; index += 8) {
        int value = samples[index] < 0 ? -samples[index] : samples[index];
        if (value > peak) {
            peak = value;
        }
    }
    gAudioEnginePeak = peak;
    gAudioEngineCallbacks++;
}

// PT-BR: opens a device, `NULL` is the default one. The mixer always works with 16-bit stereo,
// SDL converts it to whatever the device needs. The original code accepted the
// format of the device, and with 5.1 sound cards the size of a sample (24
// bytes) does not divide mixer's buffer, so nothing was played at all.
static SDL_AudioDeviceID openDevice(const char* name)
{
#ifdef FALLOUT_SELFTEST
    // `AUDIOFAIL=default` - only the default device fails, `AUDIOFAIL=all` -
    // all of them.
    const char* fail = getenv("AUDIOFAIL");
    if (fail != NULL && strcmp(SDL_GetCurrentAudioDriver(), "dummy") != 0 && (name == NULL || strcmp(fail, "all") == 0)) {
        SDL_SetError("AUDIOFAIL");
        return 0;
    }
#endif

    SDL_AudioSpec desiredSpec;
    memset(&desiredSpec, 0, sizeof(desiredSpec));
    desiredSpec.freq = 22050;
    desiredSpec.format = AUDIO_S16SYS;
    desiredSpec.channels = 2;
    desiredSpec.samples = 1024;
    desiredSpec.callback = audioEngineMixin;
    return SDL_OpenAudioDevice(name, 0, &desiredSpec, &gAudioEngineSpec, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
}

// PT-BR: when audio system of Windows is stuck, DirectSound opens a device but
// asks for data again and again without playing it. Speech and music would end
// much earlier than they should.
static bool deviceKeepsPace(SDL_AudioDeviceID deviceId)
{
    gAudioEngineCallbacks = 0;
    SDL_PauseAudioDevice(deviceId, 0);
    SDL_Delay(300);
    SDL_PauseAudioDevice(deviceId, 1);

    int expected = 300 * gAudioEngineSpec.freq / gAudioEngineSpec.samples / 1000;
    int count = gAudioEngineCallbacks.exchange(0);
    return count > 0 && count <= expected * 2 + 10;
}

// PT-BR: looks for a device which really plays, with every driver.
static bool findDevice(bool useDefault)
{
    int driverCount = SDL_GetNumAudioDrivers();
    for (int driverIndex = 0; driverIndex < driverCount; driverIndex++) {
        const char* driver = SDL_GetAudioDriver(driverIndex);
        if (strcmp(driver, "dummy") == 0 || strcmp(driver, "disk") == 0) {
            continue;
        }

        SDL_AudioQuit();
        if (SDL_AudioInit(driver) != 0) {
            continue;
        }

        int count = useDefault ? 1 : SDL_GetNumAudioDevices(0);
        for (int index = 0; index < count; index++) {
            const char* name = useDefault ? NULL : SDL_GetAudioDeviceName(index, 0);
            if (!useDefault && name == NULL) {
                continue;
            }

            const char* label = useDefault ? "default device" : name;
            gAudioEngineDeviceId = openDevice(name);
            if (gAudioEngineDeviceId == 0) {
                debug_printf("audio: %s, %s: %s\n", driver, label, SDL_GetError());
                continue;
            }

            if (deviceKeepsPace(gAudioEngineDeviceId)) {
                debug_printf("audio: %s, %s: works\n", driver, label);
                return true;
            }

            debug_printf("audio: %s, %s: does not play\n", driver, label);
            SDL_CloseAudioDevice(gAudioEngineDeviceId);
            gAudioEngineDeviceId = 0;
        }
    }
    return false;
}

bool audioEngineIsSilent()
{
    return gAudioEngineIsSilent;
}

void audioEngineLogStatus()
{
    static Uint32 lastTime = 0;
    Uint32 now = SDL_GetTicks();
    if (!audioEngineIsInitialized() || now - lastTime < 10000) {
        return;
    }
    lastTime = now;

    int playing = 0;
    for (int index = 0; index < AUDIO_ENGINE_SOUND_BUFFERS; index++) {
        if (gAudioEngineSoundBuffers[index].active && gAudioEngineSoundBuffers[index].playing) {
            playing++;
        }
    }
    debug_printf("audio: %d sounds, %d blocks, peak %d\n", playing, gAudioEngineCallbacks.exchange(0), gAudioEnginePeak.exchange(0));
}

bool audioEngineInit()
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        // PT-BR: no audio driver at all, see below.
        if (SDL_AudioInit("dummy") != 0) {
            return false;
        }
    }

    int deviceCount = SDL_GetNumAudioDevices(0);
    for (int index = 0; index < deviceCount; index++) {
        const char* name = SDL_GetAudioDeviceName(index, 0);
        debug_printf("audio: device %d: %s\n", index + 1, name != NULL ? name : "?");
    }

    gAudioEngineDeviceId = openDevice(NULL);
    if (gAudioEngineDeviceId == 0) {
        // PT-BR: `SDL_OpenAudioDevice` returns 0 on failure. Without a sound
        // device movies and music never advance and the game stays on a black
        // screen, so use a silent device instead.
        debug_printf("audio: %s\n", SDL_GetError());

        // The device chosen in Windows with every driver, then the other ones.
        if (!findDevice(true)) {
            findDevice(false);
        }

        if (gAudioEngineDeviceId == 0) {
            gAudioEngineIsSilent = deviceCount > 0;
            SDL_AudioQuit();
            if (SDL_AudioInit("dummy") == 0) {
                gAudioEngineDeviceId = openDevice(NULL);
            }
        }

        if (gAudioEngineDeviceId == 0) {
            gAudioEngineDeviceId = -1;
            return false;
        }
    }

    debug_printf("audio: driver %s, %d Hz, %d channels, %d samples\n",
        SDL_GetCurrentAudioDriver(),
        gAudioEngineSpec.freq,
        gAudioEngineSpec.channels,
        gAudioEngineSpec.samples);

    SDL_PauseAudioDevice(gAudioEngineDeviceId, 0);

    return true;
}

void audioEngineExit()
{
    if (audioEngineIsInitialized()) {
        SDL_CloseAudioDevice(gAudioEngineDeviceId);
        gAudioEngineDeviceId = -1;
    }

    if (SDL_WasInit(SDL_INIT_AUDIO)) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

void audioEnginePause()
{
    if (audioEngineIsInitialized()) {
        SDL_PauseAudioDevice(gAudioEngineDeviceId, 1);
    }
}

void audioEngineResume()
{
    if (audioEngineIsInitialized()) {
        SDL_PauseAudioDevice(gAudioEngineDeviceId, 0);
    }
}

int audioEngineCreateSoundBuffer(unsigned int size, int bitsPerSample, int channels, int rate)
{
    if (!audioEngineIsInitialized()) {
        return -1;
    }

    for (int index = 0; index < AUDIO_ENGINE_SOUND_BUFFERS; index++) {
        AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[index]);
        std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

        if (!soundBuffer->active) {
            soundBuffer->active = true;
            soundBuffer->size = size;
            soundBuffer->bitsPerSample = bitsPerSample;
            soundBuffer->channels = channels;
            soundBuffer->rate = rate;
            soundBuffer->volume = SDL_MIX_MAXVOLUME;
            soundBuffer->playing = false;
            soundBuffer->looping = false;
            soundBuffer->pos = 0;
            soundBuffer->data = malloc(size);
            soundBuffer->stream = SDL_NewAudioStream(bitsPerSample == 16 ? AUDIO_S16 : AUDIO_S8, channels, rate, gAudioEngineSpec.format, gAudioEngineSpec.channels, gAudioEngineSpec.freq);
            return index;
        }
    }

    return -1;
}

bool audioEngineSoundBufferRelease(int soundBufferIndex)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    soundBuffer->active = false;

    free(soundBuffer->data);
    soundBuffer->data = NULL;

    SDL_FreeAudioStream(soundBuffer->stream);
    soundBuffer->stream = NULL;

    return true;
}

bool audioEngineSoundBufferSetVolume(int soundBufferIndex, int volume)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    soundBuffer->volume = volume;

    return true;
}

bool audioEngineSoundBufferGetVolume(int soundBufferIndex, int* volumePtr)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    *volumePtr = soundBuffer->volume;

    return true;
}

bool audioEngineSoundBufferSetPan(int soundBufferIndex, int pan)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    // NOTE: Audio engine does not support sound panning. I'm not sure it's
    // even needed. For now this value is silently ignored.

    return true;
}

bool audioEngineSoundBufferPlay(int soundBufferIndex, unsigned int flags)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    soundBuffer->playing = true;

    if ((flags & AUDIO_ENGINE_SOUND_BUFFER_PLAY_LOOPING) != 0) {
        soundBuffer->looping = true;
    }

    return true;
}

bool audioEngineSoundBufferStop(int soundBufferIndex)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    soundBuffer->playing = false;

    return true;
}

bool audioEngineSoundBufferGetCurrentPosition(int soundBufferIndex, unsigned int* readPosPtr, unsigned int* writePosPtr)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    if (readPosPtr != NULL) {
        *readPosPtr = soundBuffer->pos;
    }

    if (writePosPtr != NULL) {
        *writePosPtr = soundBuffer->pos;

        if (soundBuffer->playing) {
            // 15 ms lead
            // See: https://docs.microsoft.com/en-us/previous-versions/windows/desktop/mt708925(v=vs.85)#remarks
            *writePosPtr += soundBuffer->rate / 150;
            *writePosPtr %= soundBuffer->size;
        }
    }

    return true;
}

bool audioEngineSoundBufferSetCurrentPosition(int soundBufferIndex, unsigned int pos)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    soundBuffer->pos = pos % soundBuffer->size;

    return true;
}

bool audioEngineSoundBufferLock(int soundBufferIndex, unsigned int writePos, unsigned int writeBytes, void** audioPtr1, unsigned int* audioBytes1, void** audioPtr2, unsigned int* audioBytes2, unsigned int flags)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    if (audioBytes1 == NULL) {
        return false;
    }

    if ((flags & AUDIO_ENGINE_SOUND_BUFFER_LOCK_FROM_WRITE_POS) != 0) {
        if (!audioEngineSoundBufferGetCurrentPosition(soundBufferIndex, NULL, &writePos)) {
            return false;
        }
    }

    if ((flags & AUDIO_ENGINE_SOUND_BUFFER_LOCK_ENTIRE_BUFFER) != 0) {
        writeBytes = soundBuffer->size;
    }

    if (writePos + writeBytes <= soundBuffer->size) {
        *(unsigned char**)audioPtr1 = (unsigned char*)soundBuffer->data + writePos;
        *audioBytes1 = writeBytes;

        if (audioPtr2 != NULL) {
            *audioPtr2 = NULL;
        }

        if (audioBytes2 != NULL) {
            *audioBytes2 = 0;
        }
    } else {
        unsigned int remainder = writePos + writeBytes - soundBuffer->size;
        *(unsigned char**)audioPtr1 = (unsigned char*)soundBuffer->data + writePos;
        *audioBytes1 = soundBuffer->size - writePos;

        if (audioPtr2 != NULL) {
            *(unsigned char**)audioPtr2 = (unsigned char*)soundBuffer->data;
        }

        if (audioBytes2 != NULL) {
            *audioBytes2 = writeBytes - (soundBuffer->size - writePos);
        }
    }

    // TODO: Mark range as locked.

    return true;
}

bool audioEngineSoundBufferUnlock(int soundBufferIndex, void* audioPtr1, unsigned int audioBytes1, void* audioPtr2, unsigned int audioBytes2)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    // TODO: Mark range as unlocked.

    return true;
}

bool audioEngineSoundBufferGetStatus(int soundBufferIndex, unsigned int* statusPtr)
{
    if (!audioEngineIsInitialized()) {
        return false;
    }

    if (!soundBufferIsValid(soundBufferIndex)) {
        return false;
    }

    AudioEngineSoundBuffer* soundBuffer = &(gAudioEngineSoundBuffers[soundBufferIndex]);
    std::lock_guard<std::recursive_mutex> lock(soundBuffer->mutex);

    if (!soundBuffer->active) {
        return false;
    }

    if (statusPtr == NULL) {
        return false;
    }

    *statusPtr = 0;

    if (soundBuffer->playing) {
        *statusPtr |= AUDIO_ENGINE_SOUND_BUFFER_STATUS_PLAYING;

        if (soundBuffer->looping) {
            *statusPtr |= AUDIO_ENGINE_SOUND_BUFFER_STATUS_LOOPING;
        }
    }

    return true;
}

} // namespace fallout
