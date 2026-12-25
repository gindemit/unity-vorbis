#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <vorbis/vorbisenc.h>

#include "VorbisPlugin.h"
#include "FloatArray.h"
#include "ErrorCodes.h"
#include "OpenFile.h"
#include "OggFileCallbacks.h"

#define SAMPLES_ARRAY_INITIAL_SIZE 4096

/* Chained ogg files can change the channel count in the middle, and then pcm has another count of arrays. */
static int32_t read_samples(OggVorbis_File* vf, float*** pcm, int32_t max_samples_to_read, int channels, int* current_section) {
    long ret = ov_read_float(vf, pcm, max_samples_to_read, current_section);
    if (ret < 0 || (ret > 0 && ov_info(vf, *current_section)->channels != channels)) {
        return ERROR_READING_OGG_STREAM;
    }
    return ret;
}

static int32_t read_all_samples(
    OggVorbis_File* vf,
    int channels,
    int32_t max_samples_to_read,
    float** samples,
    int32_t* samples_length) {

    FloatArray all_pcm;
    initFloatArray(&all_pcm, SAMPLES_ARRAY_INITIAL_SIZE);

    /*  pcm is actually an array of floating point arrays, one for each channel of audio.
        If you are decoding stereo, pcm[0] will be the array of left channel samples,
        and pcm[1] will be the right channel.
        As you might expect, pcm[0][0] will be the first sample in the left channel,
        and pcm[1][0] will be the first sample in the right channel.*/
    float** pcm;
    int current_section = 0;
    int32_t ret;
    while ((ret = read_samples(vf, &pcm, max_samples_to_read, channels, &current_section)) > 0) {
        for (int32_t j = 0; j < ret; ++j) {
            for (int i = 0; i < channels; ++i) {
                insertFloatArray(&all_pcm, pcm[i][j]);
            }
        }
        if (all_pcm.array == NULL) {
            return ERROR_MALLOC_RETURNED_NULL;
        }
    }
    if (ret < 0) {
        freeFloatArray(&all_pcm);
        return ret;
    }
    *samples = all_pcm.array;
    *samples_length = all_pcm.used;
    return 0;
}

int32_t read_all_pcm_data_from_file(
    const char* file_path,
    float** samples_to_fill,
    int32_t* samples_filled_length,
    int16_t* channels,
    int32_t* frequency,
    const int32_t max_samples_to_read) {

    vorbis_file_read_stream_state* state = NULL;
    int32_t open_result = open_read_file_stream(&state, file_path, channels, frequency);
    if (open_result != 0) {
        return open_result;
    }

    int32_t result = read_all_samples(
        &(state->vf), state->channels, max_samples_to_read, samples_to_fill, samples_filled_length);
    close_file_stream(state);
    return result;
}

int32_t read_all_pcm_data_from_memory(
    const char* memory_array,
    const int32_t memory_array_length,
    float** samples,
    int32_t* samples_length,
    int16_t* channels,
    int32_t* frequency,
    const int32_t max_samples_to_read) {

    ov_callbacks callbacks;
    ogg_file t;
    t.curPtr = t.filePtr = memory_array;
    t.fileSize = memory_array_length;

    OggVorbis_File ov;
    memset(&ov, 0, sizeof(OggVorbis_File));

    callbacks.read_func = ogg_file_callback_read_ogg;
    callbacks.seek_func = ogg_file_callback_seek_ogg;
    callbacks.close_func = ogg_file_callback_close_ogg;
    callbacks.tell_func = ogg_file_callback_tell_ogg;

    if (ov_open_callbacks((void*)&t, &ov, NULL, 0, callbacks) < 0) {
        return ERROR_INPUT_FILESTREAM_IS_NOT_OGG_STREAM;
    }

    vorbis_info* vi = ov_info(&ov, -1);

    *channels = vi->channels;
    *frequency = vi->rate;
    int32_t result = read_all_samples(&ov, vi->channels, max_samples_to_read, samples, samples_length);
    ov_clear(&ov);
    return result;
}
int32_t EXPORT_API free_samples_array_native_memory(float** samples) {
    if (*samples != NULL) {
        free(*samples);
        *samples = NULL;
    }
    return 0;
}

int32_t open_read_file_stream(vorbis_file_read_stream_state** state, const char* file_path, int16_t* channels, int32_t* frequency) {
    if (file_path == NULL) {
        return ERROR_INVALID_FILEPATH_PARAMETER;
    }

    vorbis_file_read_stream_state* state_to_return = malloc(sizeof(vorbis_file_read_stream_state));
    if (state_to_return == NULL) {
        return ERROR_MALLOC_RETURNED_NULL;
    }
    memset(state_to_return, 0, sizeof(vorbis_file_read_stream_state));
    state_to_return->file_stream = open_file_utf8(file_path, "rb");
    if (state_to_return->file_stream == NULL) {
        free(state_to_return);
        return ERROR_CANNOT_OPEN_FILE_FOR_READ;
    }

    if (ov_open_callbacks(state_to_return->file_stream, &(state_to_return->vf), NULL, 0, OV_CALLBACKS_NOCLOSE) < 0) {
        fclose(state_to_return->file_stream);
        free(state_to_return);
        return ERROR_INPUT_FILESTREAM_IS_NOT_OGG_STREAM;
    }

    vorbis_info* vi = ov_info(&(state_to_return->vf), -1);
    state_to_return->channels = vi->channels;
    *channels = vi->channels;
    *frequency = vi->rate;
    *state = state_to_return;
    return 0;
}
int32_t read_from_file_stream(vorbis_file_read_stream_state* state, float* samples_to_fill, const int32_t max_samples_to_read) {
    /*  pcm is actually an array of floating point arrays, one for each channel of audio.
    If you are decoding stereo, pcm[0] will be the array of left channel samples,
    and pcm[1] will be the right channel.
    As you might expect, pcm[0][0] will be the first sample in the left channel,
    and pcm[1][0] will be the first sample in the right channel.
    max_samples_to_read and the returned value are samples per channel, so samples_to_fill
    must have space for max_samples_to_read * channels values.*/
    long samples_actually_read = 0;
    do
    {
        float** pcm;
        const int channels = state->channels;
        int32_t samples_to_ask = max_samples_to_read - samples_actually_read;
        int32_t ret = read_samples(&(state->vf), &pcm, samples_to_ask, channels, &(state->current_section));
        if (ret == 0) {
            /* EOF */
            state->eof = 1;
        }
        else if (ret < 0) {
            return ret;
        }
        else {
            long counter = samples_actually_read * channels;
            for (int j = 0; j < ret; ++j) {
                for (int i = 0; i < channels; ++i) {
                    samples_to_fill[counter++] = pcm[i][j];
                }
            }
        }
        samples_actually_read += ret;
    } while (samples_actually_read < max_samples_to_read && (!state->eof));
    return samples_actually_read;
}
int32_t close_file_stream(vorbis_file_read_stream_state* state) {
    ov_clear(&(state->vf));
    fclose(state->file_stream);
    free(state);
    return 0;
}
