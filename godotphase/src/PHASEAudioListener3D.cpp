//
//  PHASEAudioListener3D.cpp
//
//  Copyright © 2026 Apple Inc.
//

#include "PHASEAudioListener3D.h"
#include "PHASEManager.h"
#import "PHASEWrapper.h"
#include "PHASEUtils.h"
#include <algorithm>
#include <vector>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace {

std::vector<PHASEAudioListener3D *> g_active_listeners;

void erase_active_listener(PHASEAudioListener3D *p_listener) {
	auto it = std::find(g_active_listeners.begin(), g_active_listeners.end(), p_listener);
	if (it != g_active_listeners.end()) {
		g_active_listeners.erase(it);
	}
}

} // namespace

void PHASEAudioListener3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_head_tracking", "enabled"), &PHASEAudioListener3D::set_head_tracking);
	ClassDB::bind_method(D_METHOD("get_head_tracking"), &PHASEAudioListener3D::get_head_tracking);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "head_tracking"), "set_head_tracking", "get_head_tracking");
}

PHASEAudioListener3D::~PHASEAudioListener3D() {
	// Never destroy the shared PHASE listener here: ClassDB creates temporary
	// instances to read defaults, and deferred frees during scene changes run
	// after the new scene's listener has already entered the tree.
	erase_active_listener(this);
}

void PHASEAudioListener3D::clear_active_listeners() {
	g_active_listeners.clear();
}

bool PHASEAudioListener3D::is_active_listener() const {
	return !g_active_listeners.empty() && g_active_listeners.back() == this;
}

void PHASEAudioListener3D::sync_listener_with_engine() {
	PHASEEngineWrapper *engine = [PHASEEngineWrapper existingSharedInstance];
	if (!engine || ![engine isInitialized]) {
		return;
	}
	if (![engine hasListener]) {
		if (![engine createListener]) {
			ERR_PRINT("PHASEAudioListener3D: Failed to create PHASE listener.");
			return;
		}
	}
	[engine setListenerHeadTracking:head_tracking];

	Transform3D transform = get_global_transform();
	simd_float4x4 matrix = PHASEUtils::transform_to_simd_float4x4(transform);
	[engine setListenerTransform:matrix];
}

void PHASEAudioListener3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
			phase_enter_tree();
			break;
		case NOTIFICATION_READY:
			phase_ready();
			break;
		case NOTIFICATION_PHYSICS_PROCESS:
			phase_physics_process();
			break;
		case NOTIFICATION_EXIT_TREE:
			phase_exit_tree();
			break;
	}
}

void PHASEAudioListener3D::phase_enter_tree() {
	if (Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	erase_active_listener(this);
	g_active_listeners.push_back(this);
	set_physics_process(true);
	sync_listener_with_engine();
}

void PHASEAudioListener3D::phase_ready() {
	if (Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	set_physics_process(true);
	if (is_active_listener()) {
		sync_listener_with_engine();
	}
}

void PHASEAudioListener3D::phase_physics_process() {
	if (Engine::get_singleton()->is_editor_hint() || !is_active_listener()) {
		return;
	}
	PHASEEngineWrapper *engine = [PHASEEngineWrapper existingSharedInstance];
	if (!engine || ![engine isInitialized]) {
		return;
	}
	if (![engine hasListener]) {
		if (![engine createListener]) {
			return;
		}
		[engine setListenerHeadTracking:head_tracking];
	}
	Transform3D transform = get_global_transform();
	simd_float4x4 matrix = PHASEUtils::transform_to_simd_float4x4(transform);
	[engine setListenerTransform:matrix];
}

void PHASEAudioListener3D::phase_exit_tree() {
	if (Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	bool was_in_list = std::find(g_active_listeners.begin(), g_active_listeners.end(), this) != g_active_listeners.end();
	if (!was_in_list) {
		return;
	}
	erase_active_listener(this);
	if (g_active_listeners.empty()) {
		PHASEEngineWrapper *engine = [PHASEEngineWrapper existingSharedInstance];
		if (engine && [engine hasListener]) {
			[engine destroyListener];
		}
	} else {
		g_active_listeners.back()->sync_listener_with_engine();
	}
}

void PHASEAudioListener3D::set_head_tracking(bool enabled) {
	head_tracking = enabled;
	if (!is_inside_tree() || Engine::get_singleton()->is_editor_hint() || !is_active_listener()) {
		return;
	}
	PHASEEngineWrapper *engine = [PHASEEngineWrapper existingSharedInstance];
	if (engine && [engine isInitialized] && [engine hasListener]) {
		[engine setListenerHeadTracking:enabled];
	}
}

bool PHASEAudioListener3D::get_head_tracking() const {
	return head_tracking;
}
