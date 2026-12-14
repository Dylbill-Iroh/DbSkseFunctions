
#include <chrono>
#include <memory>
#include <mutex>
#include <algorithm>
#include <vector>
#include "CameraFunctions.h"
#include "GeneralFunctions.h"
#include "RE/B/BSFixedString.h"
#include "RE/F/FunctionArguments.h"
#include "RE/P/PlayerCamera.h"

namespace CameraFuncs {
    enum ZoomType { kWorld = 0, kFirstPerson = 1 };

    struct Zoom {
        bool active = false;
        float startFov = 0.0f;
        float targetFov = 0.0f;
        float seconds = 0.0f;
        std::chrono::steady_clock::time_point startTime;
        std::vector<RE::VMStackID> waiting; //scripts paused until this zoom ends
    };

    std::mutex zoomMutex;
    Zoom zooms[2];
    bool zoomThreadRunning = false;

    float GetFov(int which) {
        auto* camera = RE::PlayerCamera::GetSingleton();
        if (!camera) {
            return -1.0f;
        }
        return which == kWorld ? camera->GetRuntimeData2().worldFOV : camera->GetRuntimeData2().firstPersonFOV;
    }

    //main thread
    void SetFov(int which, float fov) {
        SKSE::GetTaskInterface()->AddTask([which, fov]() {
            auto* camera = RE::PlayerCamera::GetSingleton();
            if (!camera) {
                return;
            }
            if (which == kWorld) {
                camera->GetRuntimeData2().worldFOV = fov;
            } else {
                camera->GetRuntimeData2().firstPersonFOV = fov;
            }
        });
    }

    //main thread: resumes a script paused in SetWorldFOV / SetFirstPersonFOV
    void ReturnToScript(RE::VMStackID stackID, bool result) {
        SKSE::GetTaskInterface()->AddTask([stackID, result]() {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (vm && vm->IsWaitingOnLatent(stackID)) { //a loaded save can have dropped the stack
                vm->ReturnLatentResult<bool>(stackID, result);
            }
        });
    }

    float GetZoomElapsedTime(const Zoom& zoom) {
        return std::chrono::duration<float>(std::chrono::steady_clock::now() - zoom.startTime).count();
    }

    //call with zoomMutex locked. Sends the event and resumes the waiting scripts (after the queued fov writes).
    //finished false: cancelled, a newer call replaced the zoom.
    void EndZoom(int which, bool finished) {
        Zoom ended = zooms[which];
        zooms[which].active = false;
        zooms[which].waiting.clear();
        float elapsed = GetZoomElapsedTime(ended);

        SKSE::GetTaskInterface()->AddTask([which, ended, elapsed, finished]() {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (!vm) {
                return;
            }
            float currentFov = GetFov(which);
            auto* args = RE::MakeFunctionArguments((float)ended.startFov, (float)ended.targetFov, (float)currentFov,
                                                   (float)ended.seconds, (float)elapsed, (bool)!finished);
            vm->SendEventAll(which == kWorld ? "OnWorldFovZoomFinished" : "OnFirstPersonFovZoomFinished", args);
            delete args; //as in your current code
        });

        for (auto stackID : ended.waiting) {
            ReturnToScript(stackID, finished);
        }
    }

    void ZoomLoop() {
        while (true) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));

            zoomMutex.lock();
            bool anyActive = false;
            for (int i = 0; i < 2; i++) {
                Zoom& zoom = zooms[i];
                if (!zoom.active) {
                    continue;
                }
                float t = GetZoomElapsedTime(zoom) / zoom.seconds; //0 to 1
                bool done = t >= 1.0f;
                if (done) {
                    t = 1.0f; //lands exactly on the target
                }
                SetFov(i, zoom.startFov + (zoom.targetFov - zoom.startFov) * t);
                if (done) {
                    EndZoom(i, true);
                } else {
                    anyActive = true;
                }
            }
            if (!anyActive) {
                zoomThreadRunning = false;
                zoomMutex.unlock();
                return;
            }
            zoomMutex.unlock();
        }
    }

    RE::BSScript::LatentStatus StartZoom(int zoomType, RE::VMStackID stackID, float fov, float seconds, bool wait) {
		logger::info("stackID[{}] which[{}] fov[{}] seconds[{}] wait[{}]", 
			stackID, zoomType, fov, seconds, wait
		);
		
        zoomMutex.lock();
        Zoom& zoom = zooms[zoomType];

        if (zoom.active) {
            EndZoom(zoomType, false); //replaced: the old zoom's waiters resume with false
        }

        if (seconds <= 0.0f || fov == GetFov(zoomType)) {
            SetFov(zoomType, fov);
            zoomMutex.unlock();
            ReturnToScript(stackID, true); //nothing to wait for
            return RE::BSScript::LatentStatus::kStarted;
        }

        zoom.active = true;
        zoom.startFov = GetFov(zoomType);
        zoom.targetFov = fov;
        zoom.seconds = seconds;
        zoom.startTime = std::chrono::steady_clock::now();
        if (wait) {
            zoom.waiting.push_back(stackID);
        }

        bool startThread = !zoomThreadRunning;
        zoomThreadRunning = true;
        zoomMutex.unlock();

        if (!wait) {
            ReturnToScript(stackID, true); //the script goes on, the zoom keeps running
        }
        if (startThread) {
            std::thread(ZoomLoop).detach();
        }
        return RE::BSScript::LatentStatus::kStarted;
    }

    RE::BSScript::LatentStatus SetWorldFOV(RE::BSScript::Internal::VirtualMachine*, RE::VMStackID stackID, RE::StaticFunctionTag*,
    float fov, float seconds, bool wait) {
        return StartZoom(kWorld, stackID, fov, seconds, wait);
    }

    RE::BSScript::LatentStatus SetFirstPersonFOV(RE::BSScript::Internal::VirtualMachine*, RE::VMStackID stackID, RE::StaticFunctionTag*,
    float fov, float seconds, bool wait) {
        return StartZoom(kFirstPerson, stackID, fov, seconds, wait);
    }

    float GetWorldFOV(RE::StaticFunctionTag*) {
        return GetFov(kWorld);
    }

    float GetFirstPersonFOV(RE::StaticFunctionTag*) {
        return GetFov(kFirstPerson);
    }

	bool IsCameraSettingFOV(int zoomType){
		bool result = false;
		zoomMutex.lock();
        Zoom& zoom = zooms[zoomType];
		result = zoom.active;
		zoomMutex.unlock();
		return result;
	}
	
	bool IsCameraSettingWorldFOV(RE::StaticFunctionTag*){
		return IsCameraSettingFOV(kWorld);
	}
	
	bool IsCameraSettingFirstPersonFOV(RE::StaticFunctionTag*){
		return IsCameraSettingFOV(kFirstPerson);
	}
	
    //from OnPreLoadGame: stop zooms. Waiting scripts belong to the old game, ReturnToScript skips them.
    void CancelZooms() {
        zoomMutex.lock();
        for (int i = 0; i < 2; i++) {
            zooms[i].active = false;
            zooms[i].waiting.clear();
        }
        zoomMutex.unlock();
    }

	//the third person camera state, also on horseback / dragon / bleedout (those derive from ThirdPersonState).
	//nullptr in first person, free camera, furniture, etc.
	RE::ThirdPersonState* GetThirdPersonState() {
		auto* camera = RE::PlayerCamera::GetSingleton();
		if (!camera || !camera->currentState) {
			return nullptr;
		}
		auto* state = camera->currentState.get();
		switch (state->id) {
			case RE::CameraState::kThirdPerson:
			case RE::CameraState::kMount:
			case RE::CameraState::kDragon:
			case RE::CameraState::kBleedout:
				return static_cast<RE::ThirdPersonState*>(state);
			default:
				return nullptr;
		}
	}

	//[x, y, z]: x = right/left, y = forward/back, z = up/down, relative to the camera's target (the player).
	std::vector<float> GetThirdPersonCameraOffset(RE::StaticFunctionTag*) {
		std::vector<float> afOffset;
		
		auto* state = GetThirdPersonState();
		if (state) {
			// offset = {state->posOffsetExpected.x, state->posOffsetExpected.y, state->posOffsetExpected.z};
			afOffset.push_back(state->posOffsetExpected.x);
			afOffset.push_back(state->posOffsetExpected.y);
			afOffset.push_back(state->posOffsetExpected.z);
		}
		
		// logger::info("offset: {}", afOffset);
		return afOffset;
	}

	//offset[x, y, z]: x = right/left, y = forward/back, z = up/down, relative to the camera's target (the player).
	void SetThirdPersonCameraOffset(RE::StaticFunctionTag*, std::vector<float> afOffset) {
		// logger::info("offset: {}", afOffset);
		
		if (afOffset.size() < 3) {
			return;
		}
		float x = afOffset[0];
		float y = afOffset[1];
		float z = afOffset[2];
		SKSE::GetTaskInterface()->AddTask([x, y, z]() { //main thread, not mid camera update
			auto* state = GetThirdPersonState();
			if (!state) {
				return;
			}
			state->posOffsetExpected = RE::NiPoint3(x, y, z); //the camera eases toward it (posOffsetActual follows)
		});
	}
	
    bool BindPapyrusFunctions(RE::BSScript::IVirtualMachine* vm) {
        vm->RegisterFunction("IsCameraSettingWorldFOV", "DbSkseFunctions", IsCameraSettingWorldFOV);
        vm->RegisterFunction("IsCameraSettingFirstPersonFOV", "DbSkseFunctions", IsCameraSettingFirstPersonFOV);
        vm->RegisterFunction("GetWorldFOV", "DbSkseFunctions", GetWorldFOV);
        vm->RegisterFunction("GetFirstPersonFOV", "DbSkseFunctions", GetFirstPersonFOV);
        vm->RegisterFunction("GetThirdPersonCameraOffset", "DbSkseFunctions", GetThirdPersonCameraOffset);
        vm->RegisterFunction("SetThirdPersonCameraOffset", "DbSkseFunctions", SetThirdPersonCameraOffset);
        vm->RegisterLatentFunction<bool>("SetWorldFOV", "DbSkseFunctions", SetWorldFOV);
        vm->RegisterLatentFunction<bool>("SetFirstPersonFOV", "DbSkseFunctions", SetFirstPersonFOV);
        return true;
    }
}