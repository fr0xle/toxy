#include <piper.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <atomic>
#include <algorithm>
#include <mutex>
#include <chrono>
#include <thread>
#include "miniaudio.h"
#include "piper_synth.hpp"
#include "globals.hpp"

void PiperSynth::data_callback(ma_device *pDevice, void *pOutput, const void *pInput, ma_uint32 frameCount) {
	//using stream now instead of self so it works for any new device instead of only the entire object
	(void)pInput;
	auto *stream = static_cast<OutputStream*>(pDevice->pUserData);
	//pDevice->pUserData fetches the empty void allocated memory pUserData every ma_device has for custom stuff. it fetches the void*.
	//static cast casts the void pointer into a pointer to this object instead
	auto *self = stream->parent;//pipersynth
	float *output = static_cast<float*>(pOutput);
	//this changes the void output buffer that the sound card has into a float so it can take the raw data from PiperSynth

	//output silence if not playing or if main thread is swapping samples
	std::unique_lock<std::mutex> lock(self->synth_lock, std::try_to_lock);
	if (!lock.owns_lock() || !stream->is_playing) {
		std::fill(output,output+frameCount,0.0f);
		return;
	}

	size_t remaining = self->current_samples.size()-stream->playhead;
	//how many frames remaining

	size_t to_copy = (frameCount < remaining) ? frameCount : remaining;
	//mini if-else statement (condition) ? value_if_true : value_if_false
	//ex: 15,000 remaining and 480 in frameCount. to_copy becomes 480
	//however, if you only have 120 left, to copy must become 120 or it will overflow

	if (to_copy>0) {
		std::copy(self->current_samples.data()+stream->playhead,self->current_samples.data()+stream->playhead+to_copy,output);
		//copy: copy(src_begin,src_end,destination); only accepts pointers
		//copies from self data to self playhead (self playhead advances the memory address of self data by being added. these are not references, these are the memory addresses) to self data + self playhead + self frames left (to_copy)

		//advance playhead
		stream->playhead+=to_copy;
	}

	//runs if audio runs out but sound cards expected buffer still has space in it
	if (to_copy < frameCount) {
		//fill the buffer from out + top_copy (the end of what the samples give) to out+frameCount (total buffer size) with white noise (0.0f)
		std::fill(output+to_copy,output+frameCount,0.0f);

		//finished playing
		stream->is_playing = false;
		//fair warning you will need to drain this by waiting a bit for the buffer to finish outputting or itll cause issues
	}
}

bool PiperSynth::initStream(OutputStream &stream, const std::string &device_name, int sample_rate) {
	stream.parent = this;
	ma_device_id device_id{};
	bool found = false;

	ma_device_info *infos = nullptr;
	ma_uint32 count = 0;
	if (ma_context_get_devices(&context,&infos,&count,nullptr,nullptr) != MA_SUCCESS) {
		std::cerr<<"error loading device: " << device_name << "\n";
		return false;
	}

	for (ma_uint32 iDevice=0;iDevice<count;iDevice+=1) {
		if (infos[iDevice].name == device_name) {
			device_id = infos[iDevice].id;
			found=true;
			break;
		}
	}

	if (!found) {
		std::cerr << "device not found " << device_name << "\n";
		return false;
	}

	//blank playback configuration struct
	ma_device_config config = ma_device_config_init(ma_device_type_playback);
	config.playback.format = ma_format_f32; //32 bit float samples
	config.playback.channels = 1;           //1 channel (mono)
	config.playback.pDeviceID = &device_id; //points to what user set as device
	config.sampleRate = sample_rate;        //has to match sample rate of piper sample or audio will get garbled (some voices have diff sample rates keep an eye out)
	config.dataCallback = &PiperSynth::data_callback;//directly points to data_callback function instead of copying it because of the &. this is run every time miniaudio needs more sound for the sound card
	config.pUserData = &stream;                //sets this object as the userdata which allows pUserData to access the variables it needs

	//open audio stream using config "config"
	ma_result res = ma_device_init(&context,&config,&stream.device);
	if (res != MA_SUCCESS) {
		std::cerr << "failed to init device" << ma_result_description(res) << "\n";
		return false;
	}
	if (ma_device_start(&stream.device) != MA_SUCCESS) {
		std::cerr << "failed to start device";
		ma_device_uninit(&stream.device);
		return false;
	}

	//tells that its ready to be used
	stream.ready = true;
	return true;
}


PiperSynth::PiperSynth(const std::filesystem::path &model_path, const std::filesystem::path &config_path, std::filesystem::path &espeak_path, int sample_rate, const std::string &device_name) {
	//initialize synth
	synth = piper_create(model_path.c_str(),config_path.c_str(),espeak_path.c_str());
	if (!synth) {
		std::cerr << "failed to initialize piper synth\n";
		return;
	}
	//initialize context
	if (ma_context_init(nullptr,0,nullptr,&context) != MA_SUCCESS) {
		std::cerr << "error on initializing device \"" << device_name << "\"\n";
		return;
	}
	context_ready = true;
	
	if (!device_name.empty()) {
		initStream(speaker,device_name,sample_rate);
	}
	initStream(sink,VSINK_NAME,sample_rate);
}
PiperSynth::~PiperSynth() {
	if (speaker.ready) {
		ma_device_uninit(&speaker.device);
	}
	if (sink.ready) {
		ma_device_uninit(&sink.device);
	}
	if (context_ready) {
		ma_context_uninit(&context);
	}
	if (synth) {
		piper_free(synth);
	}
}

bool PiperSynth::isLoaded() const {
	return synth != nullptr;
}

AudioData PiperSynth::generateOutput(const std::string input) {
	AudioData result;

	piper_synthesize_options options = piper_default_synthesize_options(synth);
	//its a struct so u can change the options
	//ex: options.length_scale = 2; options.speaker_id = 5;
	piper_synthesize_start(synth, input.c_str(), &options);

	piper_audio_chunk chunk;
	int status = PIPER_OK;
	while ((status = piper_synthesize_next(synth, &chunk)) != PIPER_ERR_GENERIC) {
		if (chunk.num_samples > 0 && chunk.samples != nullptr) {
			result.sample_rate = chunk.sample_rate;
			result.samples.insert(result.samples.end(),chunk.samples,chunk.samples + chunk.num_samples);
		}
		if (status == PIPER_DONE || chunk.is_last) {
			break;
		}
	}
	return result;
}

std::pair<std::string,std::vector<std::string>> PiperSynth::listDevices() {
	std::vector<std::string> list;
	std::string backend_device;
	ma_context context;
	if (ma_context_init(NULL,0,NULL,&context) != MA_SUCCESS) {
		std::cerr << "error initializing context";
	}

	ma_device_info *pPlaybackInfos;//output (speakers) also ma_device_info is a struct with two values: id of the device and name of the device
	ma_uint32 playbackCount; //number of outputs
	ma_device_info *pCaptureInfos;//input (microphones)
	ma_uint32 captureCount; //number of inputs
	if (ma_context_get_devices(&context,&pPlaybackInfos,&playbackCount,&pCaptureInfos,&captureCount) != MA_SUCCESS) {
		std::cerr << "error on finding devices";
	}
	for (ma_uint32 iDevice=0;iDevice<playbackCount;iDevice+=1) {
		if (pPlaybackInfos[iDevice].isDefault) {
			backend_device = pPlaybackInfos[iDevice].name;
		}
		list.push_back(pPlaybackInfos[iDevice].name);
	}
	ma_context_uninit(&context);
	return {backend_device,list};
}

bool PiperSynth::speakerPlayAudio(const AudioData &audio, bool wait) {
	if ((!speaker.ready && !sink.ready) || audio.samples.empty()) return false;
	{
		//lock the thread for a small time to properly swap audio buffer
		std::lock_guard<std::mutex> lock(synth_lock);
		current_samples = audio.samples;
		if (speaker.ready) {
			speaker.playhead = 0;
			speaker.is_playing = true;
		}
		if (sink.ready) {
			sink.playhead = 0;
			sink.is_playing = true;
		}
	}
	//since the lock is inside those brackets, it goes out of scope here and unlocks the thread automatically

	//wait boolean tells whether or not to wait for the audio to finish before returning
	if (wait) {
		while (speaker.is_playing || sink.is_playing) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(50));//waits a bit extra for the buffer to drain
	}
	return true;
}

void PiperSynth::stop() {
	std::lock_guard<std::mutex> lock(synth_lock);
	speaker.is_playing = false;
	sink.is_playing = false;
	speaker.playhead = 0;
	sink.playhead = 0;
}
