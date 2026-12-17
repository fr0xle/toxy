#ifndef TOXY_PULSE_HPP
#define TOXY_PULSE_HPP

#include <pulse/pulseaudio.h>
#include <string>
#include <utility>

struct ModuleLoadData {
	pa_threaded_mainloop *mainloop; //runs pulseaudio event loop in its own background thread that continuously replies to audio server
	uint32_t module_index = PA_INVALID_INDEX;
};

class Pulse {
	private:
		uint32_t vsink_mod = PA_INVALID_INDEX;
		uint32_t vmic_mod = PA_INVALID_INDEX;
		std::string vsink_name;
		std::string vmic_name;
		ModuleLoadData data;
		pa_context *context = nullptr;
		pa_threaded_mainloop *main = nullptr;
		//runs when audio server finishes loading module
		static void index_callback(pa_context *c, uint32_t id, void *userdata);
		static void state_callback(pa_context *c, void *userdata);
		static void success_callback(pa_context *c, int success, void *userdata);
		uint32_t load_pulse_module(pa_threaded_mainloop *main, pa_context *context, const char *name, const char *args);
		void unload_pulse_module(uint32_t module_id);
	public:
		Pulse(const std::string &vsink="Toxy_VSink",const std::string &vmic="Toxy_VMic");
		Pulse(const Pulse&) = delete;
		Pulse& operator=(const Pulse&) = delete;
		~Pulse();
		std::pair<std::string,std::string> getNames();
};

#endif
