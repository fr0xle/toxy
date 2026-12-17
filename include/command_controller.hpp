#ifndef TOXY_COMMAND_CONTROLLER_HPP
#define TOXY_COMMAND_CONTROLLER_HPP

#include <iostream>
#include <string>
#include "piper_synth.hpp"
#include "globals.hpp"

class CommandController {
	private:
		PiperSynth *synth = nullptr;
		bool speakLoop();
		bool adjustConfig();
		bool quit();
		bool help();
		bool changeModel();
		bool listModels();
	public:
		void callCommand(std::string &command_name);
};

#endif
