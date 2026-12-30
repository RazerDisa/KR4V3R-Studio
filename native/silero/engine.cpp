// LibTorch CPU engine. Only plain bytes and integers cross the DLL boundary.
#include <torch/script.h>
#include <ATen/Parallel.h>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#ifdef _WIN32
#define KR_EXPORT extern "C" __declspec(dllexport)
#else
#define KR_EXPORT extern "C" __attribute__((visibility("default")))
#endif
static std::unique_ptr<torch::jit::Module> model;
KR_EXPORT int kr_load(const char *data, int size) {
    try {
        at::set_num_threads(2);
        at::NoGradGuard guard;
        std::istringstream input(std::string(data,size),std::ios::binary);
        auto loaded=torch::jit::load(input,at::kCPU);
        loaded.eval();
        auto accent=loaded.attr("accentor").toModule();
        auto weight=accent.attr("embedding").toModule().attr("weight").toTensor();
        auto scalar=[](const c10::IValue &v){
            return v.isTensor()?v.toTensor().item<double>():v.toScalar().toDouble();
        };
        auto decoded=(weight.to(at::kFloat)-scalar(accent.attr("zero_point")))*scalar(accent.attr("scale"));
        weight.set_data(decoded);
        model=std::make_unique<torch::jit::Module>(std::move(loaded));
        return 1;
    } catch(const std::exception &e) {
        std::cerr<<e.what()<<std::endl;
        return 0;
    }
}
KR_EXPORT int kr_speak(const char *text, const char *clean, int voice, short *pcm, int capacity) {
    if(!model || voice<0 || voice>4 || capacity<=0)return 0;
    try {
        at::NoGradGuard guard;
        c10::List<std::string> sentences,words;
        sentences.push_back(std::string(text));words.push_back(std::string(clean));
        c10::List<std::optional<int64_t>> breaks;
        breaks.push_back(std::nullopt);
        auto ids=at::full({1},voice,at::TensorOptions().dtype(at::kLong));
        std::vector<torch::jit::IValue> args{sentences,words,breaks,std::vector<double>{1.0},
            std::vector<double>{1.0},ids,24000,"cpu",true,true};
        auto result=model->forward(args).toTuple();
        auto wave=result->elements()[0].toTensor()[0].flatten().clamp(-1,1).mul(32767).to(at::kShort).contiguous();
        int n=int(std::min<int64_t>(capacity,wave.numel()));
        std::memcpy(pcm,wave.data_ptr<int16_t>(),size_t(n)*2);
        return n;
    } catch(const std::exception &e) {
        std::cerr<<e.what()<<std::endl;
        return 0;
    }
}
