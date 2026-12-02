#include <jni.h>
#include "llama.h"
#include <algorithm>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
std::string bytes(JNIEnv* env, jbyteArray input) {
    std::string result(env->GetArrayLength(input), '\0');
    env->GetByteArrayRegion(input, 0, result.size(), reinterpret_cast<jbyte*>(result.data()));
    return result;
}

struct Output {
    JNIEnv* env;
    jobject job;
    jmethodID cancelled;
    jmethodID update;

    bool stopped() const { return env->CallBooleanMethod(job, cancelled); }

    void publish(const std::string& text) const {
        auto buffer = env->NewByteArray(text.size());
        if (!buffer) throw std::runtime_error("Недостаточно памяти для ответа");
        env->SetByteArrayRegion(buffer, 0, text.size(), reinterpret_cast<const jbyte*>(text.data()));
        env->CallVoidMethod(job, update, buffer);
        env->DeleteLocalRef(buffer);
    }
};

std::vector<llama_token> prompt(const llama_vocab* vocab, const char* format,
                                std::vector<llama_chat_message> chat, int budget) {
    for (;;) {
        int length = llama_chat_apply_template(format, chat.data(), chat.size(), true, nullptr, 0);
        if (length <= 0) throw std::runtime_error("Шаблон модели недоступен");
        std::vector<char> text(length + 1);
        llama_chat_apply_template(format, chat.data(), chat.size(), true, text.data(), text.size());
        int count = -llama_tokenize(vocab, text.data(), length, nullptr, 0, true, true);
        if (count > 0 && count <= budget) {
            std::vector<llama_token> tokens(count);
            if (llama_tokenize(vocab, text.data(), length, tokens.data(), count, true, true) != count)
                throw std::runtime_error("Не удалось прочитать сообщение");
            return tokens;
        }
        // Keep the system instruction and the current question.
        if (chat.size() < 4) throw std::runtime_error("Сократи сообщение, оно длиннее контекста модели");
        chat.erase(chat.begin() + 1, chat.begin() + 3);
    }
}
}

extern "C" JNIEXPORT void JNICALL
Java_gmd_wintersnow_browser_ChatSession_00024Job_generate(JNIEnv* env, jobject job, jbyteArray path,
                                                         jobjectArray messageBytes) {
    try {
        static std::once_flag initialized;
        std::call_once(initialized, [] {
            llama_log_set([](ggml_log_level, const char*, void*){}, nullptr);
            llama_backend_init();
        });
        auto klass = env->GetObjectClass(job);
        Output output{env, job, env->GetMethodID(klass,"isCancelled","()Z"),env->GetMethodID(klass,"update","([B)V")};
        if (output.stopped()) return;
        auto params = llama_model_default_params();
        params.n_gpu_layers = 0;
        using Model = std::unique_ptr<llama_model, decltype(&llama_model_free)>;
        Model model(llama_model_load_from_file(bytes(env,path).c_str(),params), llama_model_free);
        if (!model) throw std::runtime_error("Не удалось открыть встроенную модель. Проверь свободную память.");
        if (output.stopped()) return;
        std::vector<std::string> messages;
        for (int i = 0; i < env->GetArrayLength(messageBytes); ++i) {
            auto value = static_cast<jbyteArray>(env->GetObjectArrayElement(messageBytes,i));
            messages.push_back(bytes(env,value));
            env->DeleteLocalRef(value);
        }
        std::vector<llama_chat_message> chat;
        for (size_t i = 0; i < messages.size(); ++i)
            chat.push_back({i == 0 ? "system" : i % 2 ? "user" : "assistant",messages[i].c_str()});
        constexpr int contextSize = 2048, replyLimit = 256;
        const auto vocab = llama_model_get_vocab(model.get());
        auto tokens = prompt(vocab,llama_model_chat_template(model.get(),nullptr),chat,contextSize-replyLimit);
        auto cfg = llama_context_default_params();
        cfg.n_ctx = contextSize;
        cfg.n_batch = 128;
        cfg.n_threads = cfg.n_threads_batch = std::clamp(static_cast<int>(std::thread::hardware_concurrency()),1,4);
        using Context = std::unique_ptr<llama_context, decltype(&llama_free)>;
        Context ctx(llama_init_from_model(model.get(),cfg),llama_free);
        if (!ctx) throw std::runtime_error("Недостаточно памяти для ответа модели");
        for (size_t i = 0; i < tokens.size(); i += cfg.n_batch) {
            if (output.stopped()) return;
            int count = std::min<size_t>(cfg.n_batch,tokens.size()-i);
            if (llama_decode(ctx.get(),llama_batch_get_one(tokens.data()+i,count)) != 0)
                throw std::runtime_error("Не удалось обработать сообщение");
        }
        std::unique_ptr<llama_sampler, decltype(&llama_sampler_free)> sampler(llama_sampler_init_greedy(),llama_sampler_free);
        std::string response;
        for (int i = 0; i < replyLimit; ++i) {
            if (output.stopped()) return;
            auto token = llama_sampler_sample(sampler.get(),ctx.get(),-1);
            if (llama_vocab_is_eog(vocab,token)) break;
            std::vector<char> part(128);
            auto count = llama_token_to_piece(vocab,token,part.data(),part.size(),0,false);
            if (count < 0) {
                part.resize(-count);
                count = llama_token_to_piece(vocab,token,part.data(),part.size(),0,false);
            }
            if (count < 0) throw std::runtime_error("Не удалось прочитать ответ");
            response.append(part.data(),count);
            if (i % 3 == 0) output.publish(response);
            if (llama_decode(ctx.get(),llama_batch_get_one(&token,1)) != 0)
                throw std::runtime_error("Модель прервала ответ");
        }
        if (response.empty()) throw std::runtime_error("Модель вернула пустой ответ. Попробуй переформулировать вопрос.");
        output.publish(response);
    } catch (const std::exception& e) {
        if (!env->ExceptionCheck()) env->ThrowNew(env->FindClass("java/lang/IllegalStateException"), e.what());
    }
}
