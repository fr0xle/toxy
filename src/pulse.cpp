#include <pulse/pulseaudio.h>
#include <string>
#include <iostream>
#include <utility>
#include "pulse.hpp"

void Pulse::index_callback(pa_context *c, uint32_t id, void *userdata) {
	(void)c;
	auto *data = static_cast<ModuleLoadData*>(userdata);
	data->module_index = id;
	pa_threaded_mainloop_signal(data->mainloop,0);//wakes up main thread once pulseaudio has finished recieving data
}

void Pulse::state_callback(pa_context *c, void *userdata) {
	(void)c;
	auto *mainloop = static_cast<pa_threaded_mainloop*>(userdata);
	pa_threaded_mainloop_signal(mainloop,0);
}

void Pulse::success_callback(pa_context *c, int success, void *userdata) {
	(void)c;
	(void)success;
	auto *mainloop = static_cast<pa_threaded_mainloop*>(userdata);
	pa_threaded_mainloop_signal(mainloop,0);
}

uint32_t Pulse::load_pulse_module(pa_threaded_mainloop *main, pa_context *context, const char *name, const char *args) {
	ModuleLoadData data{main,PA_INVALID_INDEX};
	pa_threaded_mainloop_lock(main);//you need to lock the object because pulseaudio doesnt allow concurrent accesses to objects. every lock must have an unlock later down the line.
	
	pa_operation *operation = pa_context_load_module(context,name,args,index_callback,&data);
	while (pa_operation_get_state(operation) == PA_OPERATION_RUNNING) {
		pa_threaded_mainloop_wait(main);
	}
	pa_operation_unref(operation);
	pa_threaded_mainloop_unlock(main);
	return data.module_index;
}

void Pulse::unload_pulse_module(uint32_t module_id) {
	if (module_id == PA_INVALID_INDEX || !context || !main) return;

	pa_threaded_mainloop_lock(main);
	pa_operation *operation = pa_context_unload_module(context,module_id,success_callback,main);
	if (operation) {
		while (pa_operation_get_state(operation) == PA_OPERATION_RUNNING) {
			pa_threaded_mainloop_wait(main);
		}
		pa_operation_unref(operation);
	}
	pa_threaded_mainloop_unlock(main);
}

Pulse::Pulse(const std::string &vsink, const std::string &vmic) {
	this->vsink_name = "sink_name=" + vsink + " sink_properties=device.description=" + vsink;
	this->vmic_name = "master=" + vsink + ".monitor source_name=" + vmic + " source_properties=device.description=" + vmic;
	main = pa_threaded_mainloop_new();
	pa_mainloop_api *api = pa_threaded_mainloop_get_api(main);
	context = pa_context_new(api,"ToxyVAudioCreator");//first is the api second is the name
	
	pa_context_set_state_callback(context,state_callback,main);
	pa_threaded_mainloop_lock(main);
	pa_threaded_mainloop_start(main);
	pa_context_connect(context,nullptr,PA_CONTEXT_NOFLAGS,nullptr);//takes c, server, flags,and api. server is null so itll just use the default
	
	while (true) {
		pa_context_state_t state = pa_context_get_state(context);
		if (state == PA_CONTEXT_READY) break;
		if (!PA_CONTEXT_IS_GOOD(state)) return;
		if (!PA_CONTEXT_IS_GOOD(state)) {
			std::cerr << "pa context is NOT good :(\n";
			return;
		}
		pa_threaded_mainloop_wait(main);
	}
	pa_threaded_mainloop_unlock(main);

	//create virtual sink
	vsink_mod = load_pulse_module(main,context,"module-null-sink",vsink_name.c_str());

	//remap monitor of vsink to a vmic
	vmic_mod = load_pulse_module(main,context,"module-remap-source",vmic_name.c_str());

	std::cout << "loaded sink module: " << vsink_mod << ", mic module: " << vmic_mod << "\n";
}

Pulse::~Pulse() {
	unload_pulse_module(vmic_mod);
	unload_pulse_module(vsink_mod);

	if (context) {
		pa_context_disconnect(context);
		pa_context_unref(context);
	}
	if (main) {
		pa_threaded_mainloop_stop(main);
		pa_threaded_mainloop_free(main);
	}
}

std::pair<std::string,std::string> Pulse::getNames() {
	return {vsink_name,vmic_name};
}
