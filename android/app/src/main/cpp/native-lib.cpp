// The bridge between Kotlin (TonitorBridge.kt) and the Tonitor core (firmware/port/tonitor_core.h),
// and the audio stream (Oboe) that plays it.
#include <jni.h>
#include <android/log.h>
#include <oboe/Oboe.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

extern "C" {
#include "tonitor_core.h"
}

#define LOG_TAG "Tonitor"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

namespace {

class Callback : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
public:
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream *, void *audioData, int32_t numFrames) override {
        // The stream runs at TN_RATE (44.1 kHz, the FM-1's rate); Oboe converts it to the tablet's own rate.
        tn_render(static_cast<float *>(audioData), static_cast<uint32_t>(numFrames));
        return oboe::DataCallbackResult::Continue;
    }

    // The stream was lost (headphones unplugged, another output chosen): open a new one.
    void onErrorAfterClose(oboe::AudioStream *, oboe::Result error) override;
};

std::shared_ptr<Callback> gCallback = std::make_shared<Callback>();
std::shared_ptr<oboe::AudioStream> gStream;
std::mutex gStreamLock;               // opening and closing the stream
std::atomic<bool> gWanted{false};     // the app wants sound
std::atomic<int32_t> gDeviceRate{0};  // the tablet's own rate, for the screen
bool gInited = false;

bool openStream() {
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output)
            ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
            ->setFormat(oboe::AudioFormat::Float)
            ->setChannelCount(oboe::ChannelCount::Stereo)
            ->setSampleRate(TN_RATE)
            ->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium)
            ->setUsage(oboe::Usage::Media)
            ->setContentType(oboe::ContentType::Music)
            ->setDataCallback(gCallback)
            ->setErrorCallback(gCallback);
    std::shared_ptr<oboe::AudioStream> stream;
    oboe::Result r = builder.openStream(stream);
    if (r != oboe::Result::OK) {
        LOGW("could not open the audio stream: %s", oboe::convertToText(r));
        return false;
    }
    gStream = stream;
    gDeviceRate.store(gStream->getHardwareSampleRate() > 0 ? gStream->getHardwareSampleRate()
                                                             : gStream->getSampleRate());
    // Asks Android to keep the CPU fast enough for the audio callback (where the tablet supports it), rather than
    // running it slowly on a small core to save power.
    gStream->setPerformanceHintEnabled(true);
    tn_audio_running(1);
    r = gStream->requestStart();
    if (r != oboe::Result::OK) {
        LOGW("could not start the audio stream: %s", oboe::convertToText(r));
        gStream->close();
        gStream.reset();
        tn_audio_running(0);
        return false;
    }
    LOGI("audio: %d Hz in, %d Hz out, burst %d frames", gStream->getSampleRate(), gDeviceRate.load(),
         gStream->getFramesPerBurst());
    return true;
}

void closeStream() {
    if (gStream) {
        gStream->requestStop();
        gStream->close();
        gStream.reset();
    }
    tn_audio_running(0);
}

void Callback::onErrorAfterClose(oboe::AudioStream *, oboe::Result error) {
    LOGW("audio stream lost: %s", oboe::convertToText(error));
    // Reopened on a thread of its own: Oboe's own thread must return first.
    std::thread([] {
        std::lock_guard<std::mutex> lock(gStreamLock);
        gStream.reset();
        tn_audio_running(0);
        if (gWanted.load()) {
            openStream();
        }
    }).detach();
}

jstring str(JNIEnv *env, const char *s) { return env->NewStringUTF(s ? s : ""); }

}  // namespace

// ---- life ----

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_start(JNIEnv *, jobject) {
    std::lock_guard<std::mutex> lock(gStreamLock);
    if (!gInited) {
        tn_init(0);
        gInited = true;
    }
    gWanted.store(true);
    if (!gStream) {
        openStream();
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_stop(JNIEnv *, jobject) {
    std::lock_guard<std::mutex> lock(gStreamLock);
    gWanted.store(false);
    closeStream();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_example_tonitor_TonitorBridge_isRunning(JNIEnv *, jobject) {
    std::lock_guard<std::mutex> lock(gStreamLock);
    return gStream != nullptr;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_deviceRate(JNIEnv *, jobject) {
    return gDeviceRate.load();
}

// ---- MIDI ----

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_midi(JNIEnv *, jobject, jint status, jint data1, jint data2) {
    uint8_t m[3] = {static_cast<uint8_t>(status), static_cast<uint8_t>(data1 & 0x7F),
                    static_cast<uint8_t>(data2 < 0 ? 0 : data2 & 0x7F)};
    tn_midi(m, data2 < 0 ? 2u : 3u);
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_allNotesOff(JNIEnv *, jobject) {
    tn_all_notes_off();
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_paramCc(JNIEnv *, jobject, jint p) {
    return tn_param_cc(p);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_changes(JNIEnv *, jobject, jint strip) {
    return static_cast<jint>(tn_changes(static_cast<uint32_t>(strip)));
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_masterChanges(JNIEnv *, jobject) {
    return static_cast<jint>(tn_master_changes());
}

// ---- sounds ----

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_engine(JNIEnv *, jobject, jint strip) {
    return tn_engine(static_cast<uint32_t>(strip));
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_setEngine(JNIEnv *, jobject, jint strip, jint engine) {
    tn_set_engine(static_cast<uint32_t>(strip), engine);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_kinds(JNIEnv *, jobject, jint engine) {
    return tn_kinds(engine);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_example_tonitor_TonitorBridge_kindName(JNIEnv *env, jobject, jint engine, jint kind) {
    return str(env, tn_kind_name(engine, kind));
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_example_tonitor_TonitorBridge_kindHidden(JNIEnv *, jobject, jint engine, jint kind) {
    return tn_kind_hidden(engine, kind) != 0;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_kind(JNIEnv *, jobject, jint strip) {
    return tn_kind(static_cast<uint32_t>(strip));
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_example_tonitor_TonitorBridge_newSound(JNIEnv *, jobject, jint strip, jint kind) {
    return tn_new_sound(static_cast<uint32_t>(strip), kind) != 0;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_example_tonitor_TonitorBridge_macroName(JNIEnv *env, jobject, jint strip, jint j) {
    return str(env, tn_macro_name(static_cast<uint32_t>(strip), j));
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_modRandom(JNIEnv *, jobject, jint strip) {
    tn_mod_random(static_cast<uint32_t>(strip));
}

// ---- parameters ----

extern "C" JNIEXPORT jintArray JNICALL
Java_com_example_tonitor_TonitorBridge_paramRange(JNIEnv *env, jobject, jint p, jboolean master) {
    const tn_param_info_t *in = master ? tn_master_info(p) : tn_param_info(p);
    jint v[3] = {in ? in->min : 0, in ? in->max : 0, in ? in->def : 0};
    jintArray a = env->NewIntArray(3);
    env->SetIntArrayRegion(a, 0, 3, v);
    return a;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_example_tonitor_TonitorBridge_paramName(JNIEnv *env, jobject, jint p, jboolean master) {
    const tn_param_info_t *in = master ? tn_master_info(p) : tn_param_info(p);
    return str(env, in ? in->name : "");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_example_tonitor_TonitorBridge_valueName(JNIEnv *env, jobject, jint p, jint v) {
    const char *s = tn_param_value_name(p, v);
    return s ? env->NewStringUTF(s) : nullptr;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_example_tonitor_TonitorBridge_modDestName(JNIEnv *env, jobject, jint strip, jint v) {
    return str(env, tn_mod_dst_name(static_cast<uint32_t>(strip), v));
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_get(JNIEnv *, jobject, jint strip, jint p) {
    return tn_get(static_cast<uint32_t>(strip), p);
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_set(JNIEnv *, jobject, jint strip, jint p, jint v) {
    tn_set(static_cast<uint32_t>(strip), p, v);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_masterGet(JNIEnv *, jobject, jint p) {
    return tn_master_get(p);
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_masterSet(JNIEnv *, jobject, jint p, jint v) {
    tn_master_set(p, v);
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_perf(JNIEnv *, jobject, jint strip, jboolean down) {
    tn_perf(static_cast<uint32_t>(strip), down ? 1 : 0);
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_tonitor_TonitorBridge_tick(JNIEnv *, jobject) {
    tn_tick();
}

// ---- what to show ----

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_meter(JNIEnv *, jobject, jint strip) {
    return tn_meter(static_cast<uint32_t>(strip));
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_load(JNIEnv *, jobject) {
    return tn_load();
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_loadPeak(JNIEnv *, jobject) {
    return tn_load_peak();
}

extern "C" JNIEXPORT jint JNICALL
Java_com_example_tonitor_TonitorBridge_voices(JNIEnv *, jobject) {
    return tn_voices();
}

// ---- state ----

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_example_tonitor_TonitorBridge_saveState(JNIEnv *env, jobject) {
    size_t n = tn_state_size();
    std::unique_ptr<uint8_t[]> buf(new uint8_t[n]);
    size_t got = tn_state_save(buf.get(), n);
    if (!got) {
        return nullptr;
    }
    jbyteArray a = env->NewByteArray(static_cast<jsize>(got));
    env->SetByteArrayRegion(a, 0, static_cast<jsize>(got), reinterpret_cast<const jbyte *>(buf.get()));
    return a;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_example_tonitor_TonitorBridge_loadState(JNIEnv *env, jobject, jbyteArray data) {
    if (!data) {
        return false;
    }
    jsize n = env->GetArrayLength(data);
    std::unique_ptr<uint8_t[]> buf(new uint8_t[n > 0 ? n : 1]);
    env->GetByteArrayRegion(data, 0, n, reinterpret_cast<jbyte *>(buf.get()));
    return tn_state_load(buf.get(), static_cast<size_t>(n)) != 0;
}
