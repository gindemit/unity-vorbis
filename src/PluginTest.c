#include "VorbisPlugin.h"
#include "TestSamplesArray.h"
/* The checks below must also run in Release builds, where NDEBUG disables assert(). */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "ErrorCodes.h"
#ifndef _WIN32
#include <signal.h>
#include <sys/resource.h>
#endif

const char* OGG_TEST_FILE_NAME = "1_ogg_plugin_test.ogg";

static int nearlyEqual(float a, float b, float epsilon)
{
    float diff = fabsf(a - b);
    return diff < epsilon;
}

static void test_encode_to_file_decode_from_file() {
    write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, test_data, test_data_length, 1, 44100, 0.2f, 1024);
    float* samples;
    int32_t samples_filled_length;
    short channels;
    int32_t frequency;
    read_all_pcm_data_from_file(OGG_TEST_FILE_NAME, &samples, &samples_filled_length, &channels, &frequency, 1024);

    assert(44101 == samples_filled_length);
    assert(1 == channels);
    assert(44100 == frequency);
    for (int i = 0; i < samples_filled_length; ++i) {
        int result = nearlyEqual(test_data[i], samples[i], 0.05f);
        assert(result);
    }
    free_samples_array_native_memory(&samples);
    printf("Encode Decode Success\n");
}
static void test_read_from_file_stream() {
    short channels;
    int32_t frequency;
    vorbis_file_read_stream_state* state = NULL;
    write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, test_data, test_data_length, 1, 44100, 0.2f, 1024);
    open_read_file_stream(&state, OGG_TEST_FILE_NAME, &channels, &frequency);
    assert(1 == channels);
    assert(44100 == frequency);

    long checked_samples = 0;
    long MAX_SAMPLES_TO_LOAD = 1024;
    float* samples = (float*)malloc(sizeof(float) * MAX_SAMPLES_TO_LOAD);
    if (samples == NULL) {
        return;
    }
    while (!state->eof) {
        int32_t read_samples = read_from_file_stream(state, samples, MAX_SAMPLES_TO_LOAD);
        assert(read_samples <= MAX_SAMPLES_TO_LOAD);
        for (int32_t i = 0; i < read_samples; ++i) {
            float original = test_data[checked_samples++];
            float sample = samples[i];
            int result = nearlyEqual(original, sample, 0.05f);
            assert(result);
        }
    }
    free(samples);
    close_file_stream(state);
    printf("Read From FileStream Success\n");
}
static void test_encode_to_memory() {
    unsigned char *memory_buffer = NULL;
    int32_t memory_buffer_length = 0;
    
    write_all_pcm_data_to_memory(
        &memory_buffer,
        &memory_buffer_length,
        test_data,
        test_data_length,
        1,
        44100,
        0.2f,
        1024);
    assert(memory_buffer != NULL);
    assert(memory_buffer_length > 0);
    write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, test_data, test_data_length, 1, 44100, 0.2f, 1024);
    FILE *orig_file_stream = fopen(OGG_TEST_FILE_NAME, "rb");
    if (orig_file_stream == NULL) {
        return;
    }
    size_t compared_bytes_count = 0;
    unsigned char buffer[1024];
    while (!feof(orig_file_stream)) {
        size_t actually_read = fread(buffer, sizeof(unsigned char), 1024, orig_file_stream);
        for (size_t i = 0; i < actually_read; ++i) {
            assert(memory_buffer[compared_bytes_count++] == buffer[i]);
        }
    }
    fclose(orig_file_stream);
    free_memory_array_for_write_all_pcm_data(memory_buffer);
    printf("Write to memory buffer success\n");
}
static void test_decode_from_memory() {
    unsigned char *memory_buffer = NULL;
    int32_t memory_buffer_length = 0;

    write_all_pcm_data_to_memory(
        &memory_buffer,
        &memory_buffer_length,
        test_data,
        test_data_length,
        1,
        44100,
        0.2f,
        1024);
    assert(memory_buffer != NULL);
    assert(memory_buffer_length > 0);

    float *samples;
    int32_t samples_filled_length;
    short channels;
    int32_t frequency;
    read_all_pcm_data_from_memory(
        memory_buffer,
        memory_buffer_length,
        &samples,
        &samples_filled_length,
        &channels,
        &frequency,
        4096);


    assert(44101 == samples_filled_length);
    assert(1 == channels);
    assert(44100 == frequency);
    for (int i = 0; i < samples_filled_length; ++i) {
        int result = nearlyEqual(test_data[i], samples[i], 0.05f);
        assert(result);
    }
    free_samples_array_native_memory(&samples);
    free_memory_array_for_write_all_pcm_data(memory_buffer);
    printf("Decode From Memory Success\n");
}


/* The buffer is allocated with the exact size, so AddressSanitizer reports any read past its end. */
static float* create_sine_samples(int32_t frames, int16_t channels) {
    float* samples = (float*)malloc(sizeof(float) * frames * channels);
    assert(samples != NULL);
    for (int32_t i = 0; i < frames; ++i) {
        samples[i * channels] = 0.5f * sinf(i * 0.05f);
        if (channels == 2) {
            samples[i * channels + 1] = 0.25f * sinf(i * 0.02f);
        }
    }
    return samples;
}
static void assert_samples_equal(const float* expected, const float* actual, int32_t length) {
    for (int32_t i = 0; i < length; ++i) {
        assert(nearlyEqual(expected[i], actual[i], 0.1f));
    }
}
static void test_round_trip_keeps_exact_length(int32_t frames, int16_t channels, int32_t chunk) {
    float* source = create_sine_samples(frames, channels);
    char* bytes = NULL;
    int32_t bytes_length = 0;
    assert(0 == write_all_pcm_data_to_memory(&bytes, &bytes_length, source, frames * channels, channels, 44100, 0.9f, chunk));

    float* decoded = NULL;
    int32_t decoded_length = 0;
    int16_t decoded_channels = 0;
    int32_t decoded_frequency = 0;
    assert(0 == read_all_pcm_data_from_memory(bytes, bytes_length, &decoded, &decoded_length, &decoded_channels, &decoded_frequency, chunk));
    assert(channels == decoded_channels);
    assert(44100 == decoded_frequency);
    assert(frames * channels == decoded_length);
    assert_samples_equal(source, decoded, decoded_length);
    free_samples_array_native_memory(&decoded);

    assert(0 == write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, source, frames * channels, channels, 44100, 0.9f, chunk));
    assert(0 == read_all_pcm_data_from_file(OGG_TEST_FILE_NAME, &decoded, &decoded_length, &decoded_channels, &decoded_frequency, chunk));
    assert(channels == decoded_channels);
    assert(frames * channels == decoded_length);
    assert_samples_equal(source, decoded, decoded_length);
    free_samples_array_native_memory(&decoded);

    free_memory_array_for_write_all_pcm_data(bytes);
    free(source);
}
static void test_round_trips() {
    const int32_t frames[] = { 1, 2, 100, 1023, 1024, 1025, 1408, 2048, 5000, 44100 };
    const int32_t chunks[] = { 1, 1000, 1024, 4096 };
    for (int16_t channels = 1; channels <= 2; ++channels) {
        for (size_t f = 0; f < sizeof(frames) / sizeof(frames[0]); ++f) {
            for (size_t c = 0; c < sizeof(chunks) / sizeof(chunks[0]); ++c) {
                test_round_trip_keeps_exact_length(frames[f], channels, chunks[c]);
            }
        }
    }
    printf("Round Trips Keep Exact Length Success\n");
}
static void test_stereo_file_stream() {
    const int32_t frames = 10000;
    const int32_t max_frames = 1500;
    float* source = create_sine_samples(frames, 2);
    assert(0 == write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, source, frames * 2, 2, 44100, 0.9f, 1024));

    vorbis_file_read_stream_state* state = NULL;
    int16_t channels = 0;
    int32_t frequency = 0;
    assert(0 == open_read_file_stream(&state, OGG_TEST_FILE_NAME, &channels, &frequency));
    assert(2 == channels);
    assert(44100 == frequency);

    float* buffer = (float*)malloc(sizeof(float) * max_frames * 2);
    assert(buffer != NULL);
    int32_t total = 0;
    int32_t read;
    while ((read = read_from_file_stream(state, buffer, max_frames)) > 0) {
        assert(read <= max_frames);
        assert(total + read <= frames);
        assert_samples_equal(source + total * 2, buffer, read * 2);
        total += read;
    }
    assert(0 == read);
    assert(frames == total);
    free(buffer);
    free(source);
    close_file_stream(state);
    printf("Stereo File Stream Success\n");
}
static void write_test_file(const char* bytes, size_t length) {
    FILE* file = fopen(OGG_TEST_FILE_NAME, "wb");
    assert(file != NULL);
    assert(length == fwrite(bytes, 1, length, file));
    fclose(file);
}
static void assert_file_and_memory_fail(const char* bytes, int32_t length) {
    float* samples = NULL;
    int32_t samples_length = 0;
    int16_t channels = 0;
    int32_t frequency = 0;
    vorbis_file_read_stream_state* state = NULL;

    write_test_file(bytes, length);
    assert(ERROR_INPUT_FILESTREAM_IS_NOT_OGG_STREAM == read_all_pcm_data_from_file(OGG_TEST_FILE_NAME, &samples, &samples_length, &channels, &frequency, 1024));
    assert(NULL == samples);
    assert(ERROR_INPUT_FILESTREAM_IS_NOT_OGG_STREAM == open_read_file_stream(&state, OGG_TEST_FILE_NAME, &channels, &frequency));
    assert(NULL == state);
    /* On Windows this fails if the decoder left the file open. */
    assert(0 == remove(OGG_TEST_FILE_NAME));

    assert(ERROR_INPUT_FILESTREAM_IS_NOT_OGG_STREAM == read_all_pcm_data_from_memory(bytes, length, &samples, &samples_length, &channels, &frequency, 1024));
    assert(NULL == samples);
}
static void test_invalid_input_returns_error() {
    char garbage[5000];
    for (size_t i = 0; i < sizeof(garbage); ++i) {
        garbage[i] = (char)(i * 31 + 7);
    }
    assert_file_and_memory_fail(garbage, sizeof(garbage));
    assert_file_and_memory_fail(garbage, 0);

    /* A valid file that is cut off inside of the headers */
    float* source = create_sine_samples(5000, 2);
    char* bytes = NULL;
    int32_t bytes_length = 0;
    assert(0 == write_all_pcm_data_to_memory(&bytes, &bytes_length, source, 10000, 2, 44100, 0.4f, 1024));
    assert_file_and_memory_fail(bytes, 200);
    free_memory_array_for_write_all_pcm_data(bytes);
    free(source);

    float* samples = NULL;
    int32_t samples_length = 0;
    int16_t channels = 0;
    int32_t frequency = 0;
    assert(ERROR_CANNOT_OPEN_FILE_FOR_READ == read_all_pcm_data_from_file("missing_file.ogg", &samples, &samples_length, &channels, &frequency, 1024));
    assert(ERROR_INVALID_FILEPATH_PARAMETER == read_all_pcm_data_from_file(NULL, &samples, &samples_length, &channels, &frequency, 1024));
    assert(NULL == samples);
    printf("Invalid Input Returns Error Success\n");
}
static void test_non_english_file_name() {
    /* "test" in Russian and "sound" in Japanese, encoded in UTF-8 */
    const char* file_name = "\xD1\x82\xD0\xB5\xD1\x81\xD1\x82_\xE9\x9F\xB3.ogg";
    float* source = create_sine_samples(5000, 2);
    assert(0 == write_all_pcm_data_to_file(file_name, source, 10000, 2, 44100, 0.9f, 1024));

    float* decoded = NULL;
    int32_t decoded_length = 0;
    int16_t channels = 0;
    int32_t frequency = 0;
    assert(0 == read_all_pcm_data_from_file(file_name, &decoded, &decoded_length, &channels, &frequency, 1024));
    assert(10000 == decoded_length);
    assert_samples_equal(source, decoded, decoded_length);
    free_samples_array_native_memory(&decoded);
    free(source);

    /* Fails if the file was created with a garbled name */
#ifdef _WIN32
    assert(0 == _wremove(L"\x0442\x0435\x0441\x0442_\x97F3.ogg"));
#else
    assert(0 == remove(file_name));
#endif
    printf("Non English File Name Success\n");
}

/* Gives every page of the stream a new serial number, because the streams of a chained file must differ. */
static void set_stream_serial(unsigned char* bytes, int32_t length, unsigned char serial) {
    unsigned char* page = bytes;
    while (page < bytes + length) {
        long segments = page[26];
        ogg_page og;
        og.header = page;
        og.header_len = 27 + segments;
        og.body = page + og.header_len;
        og.body_len = 0;
        for (long i = 0; i < segments; ++i) {
            og.body_len += page[27 + i];
        }
        page[14] = serial;
        ogg_page_checksum_set(&og);
        page += og.header_len + og.body_len;
    }
}
static void test_chained_streams(int16_t first_channels, int16_t second_channels) {
    const int32_t frames = 44100;
    const int16_t stream_channels[] = { first_channels, second_channels };
    char* bytes[2] = { NULL, NULL };
    int32_t lengths[2] = { 0, 0 };
    for (int i = 0; i < 2; ++i) {
        float* source = create_sine_samples(frames, stream_channels[i]);
        /* Noise makes the stream long enough to need several ogg pages. */
        uint32_t noise = 1;
        for (int32_t j = 0; j < frames * stream_channels[i]; ++j) {
            noise = noise * 1664525u + 1013904223u;
            source[j] += 0.2f * (noise >> 16) / 65536.0f;
        }
        assert(0 == write_all_pcm_data_to_memory(&bytes[i], &lengths[i], source, frames * stream_channels[i], stream_channels[i], 44100, 0.4f, 1024));
        set_stream_serial((unsigned char*)bytes[i], lengths[i], (unsigned char)(i + 1));
        free(source);
    }
    int32_t chained_length = lengths[0] + lengths[1];
    char* chained = (char*)malloc(chained_length);
    assert(chained != NULL);
    memcpy(chained, bytes[0], lengths[0]);
    memcpy(chained + lengths[0], bytes[1], lengths[1]);
    write_test_file(chained, chained_length);

    int same_channels = first_channels == second_channels;
    int32_t expected_result = same_channels ? 0 : ERROR_READING_OGG_STREAM;
    int32_t expected_length = same_channels ? 2 * frames * first_channels : 0;
    float* samples = NULL;
    int32_t samples_length = 0;
    int16_t channels = 0;
    int32_t frequency = 0;
    assert(expected_result == read_all_pcm_data_from_memory(chained, chained_length, &samples, &samples_length, &channels, &frequency, 1024));
    assert(expected_length == samples_length);
    free_samples_array_native_memory(&samples);
    samples_length = 0;
    assert(expected_result == read_all_pcm_data_from_file(OGG_TEST_FILE_NAME, &samples, &samples_length, &channels, &frequency, 1024));
    assert(expected_length == samples_length);
    free_samples_array_native_memory(&samples);

    vorbis_file_read_stream_state* state = NULL;
    assert(0 == open_read_file_stream(&state, OGG_TEST_FILE_NAME, &channels, &frequency));
    float* buffer = (float*)malloc(sizeof(float) * 1000 * channels);
    assert(buffer != NULL);
    int32_t read;
    while ((read = read_from_file_stream(state, buffer, 1000)) > 0) {
    }
    assert(expected_result == read);
    free(buffer);
    close_file_stream(state);

    free(chained);
    free_memory_array_for_write_all_pcm_data(bytes[0]);
    free_memory_array_for_write_all_pcm_data(bytes[1]);
}
static void test_chained_files() {
    test_chained_streams(1, 1);
    test_chained_streams(2, 2);
    test_chained_streams(2, 1);
    test_chained_streams(1, 2);
    printf("Chained Files Success\n");
}
static void test_invalid_arguments_keep_existing_file() {
    const char content[] = "existing content";
    float samples[100] = { 0 };
    write_test_file(content, sizeof(content));
    assert(ERROR_INVALID_BASE_QUALITY_PARAMETER == write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, samples, 100, 1, 44100, 2.0f, 1024));
    assert(ERROR_INVALID_FREQUENCY_PARAMETER == write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, samples, 100, 1, 1, 0.4f, 1024));

    char actual[sizeof(content)] = { 0 };
    FILE* file = fopen(OGG_TEST_FILE_NAME, "rb");
    assert(file != NULL);
    assert(sizeof(content) == fread(actual, 1, sizeof(content), file));
    fclose(file);
    assert(0 == memcmp(content, actual, sizeof(content)));
    printf("Invalid Arguments Keep Existing File Success\n");
}
static void test_huge_read_chunk() {
    float* source = create_sine_samples(5000, 1);
    char* bytes = NULL;
    int32_t bytes_length = 0;
    assert(0 == write_all_pcm_data_to_memory(&bytes, &bytes_length, source, 5000, 1, 44100, 0.4f, INT32_MAX));
    float* samples = NULL;
    int32_t samples_length = 0;
    int16_t channels = 0;
    int32_t frequency = 0;
    assert(0 == read_all_pcm_data_from_memory(bytes, bytes_length, &samples, &samples_length, &channels, &frequency, INT32_MAX));
    assert(5000 == samples_length);
    free_samples_array_native_memory(&samples);
    free_memory_array_for_write_all_pcm_data(bytes);
    free(source);
    printf("Huge Read Chunk Success\n");
}
#ifndef _WIN32
/* The file size limit makes writes fail in the same way as a full disk. */
static void test_full_disk_returns_error() {
    struct rlimit old_limit;
    assert(0 == getrlimit(RLIMIT_FSIZE, &old_limit));
    struct rlimit new_limit = old_limit;
    new_limit.rlim_cur = 2000;
    signal(SIGXFSZ, SIG_IGN);
    fflush(stdout);

    float* source = create_sine_samples(44100, 1);
    assert(0 == setrlimit(RLIMIT_FSIZE, &new_limit));
    int32_t result = write_all_pcm_data_to_file(OGG_TEST_FILE_NAME, source, 44100, 1, 44100, 0.4f, 1024);
    assert(0 == setrlimit(RLIMIT_FSIZE, &old_limit));
    assert(ERROR_WRITING_FILE == result);
    free(source);
    printf("Full Disk Returns Error Success\n");
}
#endif

int main(int argc, char** argv) {
    /* Pass a test name to run only one test. */
    const char* only = argc > 1 ? argv[1] : NULL;
#define RUN_TEST(test) if (only == NULL || strcmp(only, #test) == 0) { test(); fflush(stdout); }
    RUN_TEST(test_encode_to_file_decode_from_file)
    RUN_TEST(test_read_from_file_stream)
    RUN_TEST(test_encode_to_memory)
    RUN_TEST(test_decode_from_memory)
    RUN_TEST(test_round_trips)
    RUN_TEST(test_stereo_file_stream)
    RUN_TEST(test_invalid_input_returns_error)
    RUN_TEST(test_non_english_file_name)
    RUN_TEST(test_chained_files)
    RUN_TEST(test_invalid_arguments_keep_existing_file)
    RUN_TEST(test_huge_read_chunk)
#ifndef _WIN32
    RUN_TEST(test_full_disk_returns_error)
#endif
    return 0;
}
