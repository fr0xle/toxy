#ifndef TOXY_PIPER_SYNTH_HPP
#define TOXY_PIPER_SYNTH_HPP

#include <piper.h>
#include <filesystem>
#include <vector>
#include <utility>
#include <mutex>
#include <atomic>
#include "miniaudio.h"

struct AudioData {
	std::vector<float> samples;
	int sample_rate = 22050;
};

class PiperSynth {
	private:
		piper_synthesizer *synth = nullptr;
		//outputstream allows for multiple devices to be initialized
		struct OutputStream {
			ma_device device{};
			bool ready = false;
			size_t playhead = 0;
			std::atomic<bool> is_playing{false};
			PiperSynth *parent = nullptr;
		};
		OutputStream speaker;
		OutputStream sink;

		ma_context context{};
		bool context_ready = false;

		std::mutex synth_lock;
		std::vector<float> current_samples;

		static void data_callback(ma_device *pDevice, void *pOutput, const void *pInput, ma_uint32 frameCount);
		bool initStream(OutputStream &stream, const std::string &device_name, int sample_rate);
	public:
		PiperSynth(const std::filesystem::path &model_path,const std::filesystem::path &config_path, std::filesystem::path &espeak_path, int sample_rate = 22050,const std::string &device_name="");
		~PiperSynth();
		//stop it if set synth equal to itself in any way
		PiperSynth(const PiperSynth&) = delete;
		PiperSynth& operator=(const PiperSynth&) = delete;

		bool isLoaded() const;
		AudioData generateOutput(const std::string input);
		static std::pair<std::string,std::vector<std::string>> listDevices();
		bool speakerPlayAudio(const AudioData &audio, bool wait = true);
		void stop();
};
#endif
