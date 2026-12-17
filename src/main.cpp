#include <iostream>
#include <filesystem>
#include <string>
#include <cctype>
#include <csignal>
#include <piper.h>
#include "piper_synth.hpp"
#include "pulse.hpp"
#include <stdio.h>
//make it so that you have a folder that saves config
//commands for stuff instead of just pure input
//i also have to figure out how to do the model folder because unlike the libraries they can't be baked into the executable they have to comoe seperately. do i figure out how to control a folder in a .config file/folder? yeah im probably gonna have to


using namespace std;

namespace {//putting these in an unnamed namespace restricts them to just main.cpp (replaces static for private globals)
	volatile sig_atomic_t g_stop = 0;

	void handle_signal(int) {
		g_stop=1;
		fprintf(stdout,"exiting...");
		fflush(stdout); 
	}
}

int main() {
	struct sigaction sigact {};
	sigact.sa_handler = handle_signal;
	sigemptyset(&sigact.sa_mask);
	sigact.sa_flags = 0;
	sigaction(SIGINT, &sigact, nullptr);
	sigaction(SIGTERM, &sigact, nullptr);

	bool backend_default = false;
	int set_output_device = 0;
	filesystem::path root = filesystem::canonical("/proc/self/exe").parent_path().parent_path();
	filesystem::path model_path = root / "models" / "en_US-hfc_female-medium.onnx";
	filesystem::path config_path = root / "models" / "en_US-hfc_female-medium.onnx.json";
	filesystem::path espeak_path = root / "share" / "espeak-ng-data";

	//string default_output_device
	//vector<string> output_device_list
	auto [default_output_device,output_device_list] = PiperSynth::listDevices();
	for (int i=0;i<static_cast<int>(output_device_list.size());i++) {
		cout << "#" << (i+1) << ": " << output_device_list.at(i) << "\n";
	}
	cout << endl;

	string input;
	bool valid_input = false;

	do {
		cout << "which would you like to set as the default [type \"default\" for default]? ";
		getline(cin, input);

		bool is_number = !input.empty() && std::all_of(input.begin(), input.end(), [](unsigned char c) {return std::isdigit(c);});
		if (input=="default" || input.empty()) {
			backend_default = true;
			set_output_device = 0;
			valid_input = true;
		}
		else if (is_number) {
			set_output_device = std::stoi(input)-1;
			valid_input = (set_output_device >= 0 && set_output_device < static_cast<int>(output_device_list.size()));
		}
	} while (!valid_input);
	if (!backend_default) {
		default_output_device = output_device_list.at(set_output_device);
	}
	cout << "set \"" << default_output_device << "\" as default" << "\n";
	cout << "loading...\n";
	Pulse audioController;
	PiperSynth talker(model_path,config_path,espeak_path,22050,default_output_device);
	if (!talker.isLoaded()) {
		cerr << "piper talker not loaded properly";
		return 1;
	}
	while (!g_stop) { 
		cout << "> ";
		getline(cin, input);
		AudioData output = talker.generateOutput(input);
		talker.speakerPlayAudio(output);
		talker.stop();
	}
	return 0;
}
