#include "MapMarker.h"
#include "GeneralFunctions.h"
#include "RE/E/ExtraMapMarker.h"
#include "RE/E/ExtraTeleport.h"
#include "RE/L/LocalMapCamera.h"
#include "RE/N/NiPoint3.h"
#include "RE/T/TESFullName.h"
#include "RE/T/TypeTraits.h"
#include "SKSE/Logger.h"
#include "UIGfx.h"
#include "RE/B/BSCoreTypes.h"
#include "RE/B/BSPointerHandle.h"
#include "RE/H/HUDNotifications.h"
#include "RE/L/LocalMapMenu.h"
#include "RE/M/MapMenuMarker.h"
#include "RE/T/TESObjectREFR.h"
#include "RE/T/TESWorldSpace.h"
#include "REL/Module.h"
#include "SharedVariables.h"
#include "Serialization.h"
#include "magic_enum/magic_enum.hpp"
#include "magic_enum/magic_enum_all.hpp"
#include <cstddef>
#include <format>
#include <json/json.h>
#include <string>
#include <unordered_set>
#include <vector>

bool IsMapMarkerCpp(RE::TESObjectREFR* mapMarker) {
    if (!gfuncs::IsFormValid(mapMarker)) {
        // logger::warn("IsMapMarker: mapMarker doesn't exist");
        return false;
    }

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        // logger::debug("map marker list not found for {}", gfuncs::GetFormDataString(mapMarker));
        return false;
    }

    if (!mapMarkerData->mapData) {
        // logger::debug("mapData not found for {}", gfuncs::GetFormDataString(mapMarker));
        return false;
    }

    return true;
}

bool IsMapMarker(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker) {
    logger::trace("function called");

    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("IsMapMarker: mapMarker doesn't exist");
        return false;
    }

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        logger::debug("map marker list not found for {}", gfuncs::GetFormDataString(mapMarker));
        return false;
    }

    if (!mapMarkerData->mapData) {
        logger::debug("mapData not found for {}", gfuncs::GetFormDataString(mapMarker));
        return false;
    }

    return true;
}

bool SetMapMarkerVisible(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, bool visible) {
    logger::trace("function called");

    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("mapMarker isn't a valid form");
        return false;
    }

    auto* marker = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();
    if (!marker) {
        logger::warn("mapMarker ref[{}] isn't a mapMarker", gfuncs::GetFormName(mapMarker));
        return false;
    }

    if (!marker->mapData) {
        logger::warn("marker->mapData for ref[{}] doesn't exist", gfuncs::GetFormName(mapMarker));
        return false;
    }

    if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) != visible) {
        marker->mapData->SetVisible(visible);
        return (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == visible);
    }

    return false;
}

bool IsRefVisibleOnLocalMap(RE::StaticFunctionTag*, RE::TESObjectREFR* ref) {
	if (!gfuncs::IsFormValid(ref)) {
		logger::warn("ref doesn't exist");
		return false;
	}
	
	auto* ui = RE::UI::GetSingleton();
	if (!ui) {
		logger::warn("ui doesn't exist");
		return false;
	}
	
	RE::GPtr<RE::MapMenu> menu = ui->GetMenu<RE::MapMenu>();
	if (!menu) {
		logger::warn("MapMenu not found");
		return false;
	}
	
	int size = 0;
	RE::BSTArray<RE::MapMenuMarker>* markers = nullptr;
	
	if (REL::Module::IsVR()) {
		auto* data = menu->GetVRRuntimeData();
		if (data){
			RE::LocalMapMenu* localMapMenu = &data->localMapMenu; 
			if (localMapMenu){ 
				auto* localData = &localMapMenu->GetRuntimeData();
				if (localData){
					markers = &localMapMenu->mapMarkers;  
					if (markers){
						size = markers->size();
					}
				}
			} 
		}
	} 
	else { 
		auto* data = menu->GetRuntimeData();
		if (data){
			RE::LocalMapMenu* localMapMenu = &data->localMapMenu; 
			if (localMapMenu){ 
				auto* localData = &localMapMenu->GetRuntimeData();
				if (localData){
					markers = &localMapMenu->mapMarkers;  
					if (markers){
						size = markers->size();
					}
				}
			} 
		}
	}

	logger::trace("markers size[{}]", size);
	
	if (size == 0 || !markers) {
		return false;   // local markers not found
	}
	
	//int32_t
	for (std::size_t i = 0; i < markers->size(); i++) {
		RE::RefHandle handle = (*markers)[(int32_t)i].ref; 
		
		RE::TESObjectREFR* akRef = gfuncs::GetRefFromHandle(handle);
		if (gfuncs::IsFormValid(akRef)){
			if (akRef == ref){
				return true;
			}
		}
	}
	
	return false;
} 

std::vector<RE::TESObjectREFR*> GetRefsVisibleOnTheLocalMap(RE::StaticFunctionTag*) {
	std::vector<RE::TESObjectREFR*> refs; 
	
	auto* ui = RE::UI::GetSingleton();
	if (!ui) {
		logger::warn("ui doesn't exist");
		return refs;
	}
	
	RE::GPtr<RE::MapMenu> menu = ui->GetMenu<RE::MapMenu>();
	if (!menu) {
		logger::warn("MapMenu not found");
		return refs;
	}
	
	int size = 0;
	RE::BSTArray<RE::MapMenuMarker>* markers = nullptr;
	
	if (REL::Module::IsVR()) {
		auto* data = menu->GetVRRuntimeData();
		if (data){
			RE::LocalMapMenu* localMapMenu = &data->localMapMenu; 
			if (localMapMenu){ 
				auto* localData = &localMapMenu->GetRuntimeData();
				if (localData){
					markers = &localMapMenu->mapMarkers;  
					if (markers){
						size = markers->size();
					}
				}
			} 
		}
	} 
	else { 
		auto* data = menu->GetRuntimeData();
		if (data){
			RE::LocalMapMenu* localMapMenu = &data->localMapMenu; 
			if (localMapMenu){ 
				auto* localData = &localMapMenu->GetRuntimeData();
				if (localData){
					markers = &localMapMenu->mapMarkers;  
					if (markers){
						size = markers->size();
					}
				}
			} 
		}
	}

	logger::trace("markers size[{}]", size);
	
	if (size == 0 || !markers) {
		return refs;   // local markers not found
	}
	
	for (std::size_t i = 0; i < markers->size(); i++) {
		RE::RefHandle handle = (*markers)[(int32_t)i].ref; 
		
		RE::TESObjectREFR* akRef = gfuncs::GetRefFromHandle(handle);
		if (gfuncs::IsFormValid(akRef)){
			refs.push_back(akRef);
		}
	}
	
	return refs;
}

bool SetCanFastTravelToMarker(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, bool canTravelTo) {
    logger::trace("function called");

    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("mapMarker isn't a valid form");
        return false;
    }

    auto* marker = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();
    if (!marker) {
        logger::warn("mapMarker ref[{}] isn't a mapMarker", gfuncs::GetFormName(mapMarker));
        return false;
    }

    if (!marker->mapData) {
        logger::warn("marker->mapData for ref[{}] doesn't exist", gfuncs::GetFormName(mapMarker));
        return false;
    }

    if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) != canTravelTo) {
        if (canTravelTo) {
            marker->mapData->flags.set(RE::MapMarkerData::Flag::kCanTravelTo);
        }
        else {
            marker->mapData->flags.reset(RE::MapMarkerData::Flag::kCanTravelTo);
        }
        return (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == canTravelTo);
    }
    else {
        return true; 
    }
}

//return -1 for mapMarker not valid, 0 for disabled, 1 for invisible, 2 for visible but can't fast travel to, 3 for visible and can fast travel to.
int GetMapMarkerVisibilityStatus(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker){
	if (!gfuncs::IsFormValid(mapMarker)){
		return -1;
	}
	
	auto* marker = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();
    if (!marker) {
        logger::warn("mapMarker ref[{}] isn't a mapMarker", gfuncs::GetFormName(mapMarker));
        return -1;
    }

    if (!marker->mapData) {
        logger::warn("marker->mapData for ref[{}] doesn't exist", gfuncs::GetFormName(mapMarker));
        return -1;
    }

	if (mapMarker->IsDisabled()){
		return 0;
	}
	
	bool visible = marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible);
	bool canTravelTo = marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo);
	
	if (visible && canTravelTo){
		return 3;
	}
	else if (visible && !canTravelTo){
		return 2;
	}
	else {
		return 1;
	}
}

std::vector<int> GetMapMarkerVisibilityStatuses(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers){ 
	std::vector<int> v; 
	for (auto* marker : mapMarkers){
		v.push_back(GetMapMarkerVisibilityStatus(nullptr, marker));
	}
	return v;
}

// Get all map markers valid for the current worldspace or interior cell grid
RE::BSTArray<RE::ObjectRefHandle>* GetPlayerMapMarkers() {
	auto* player = RE::PlayerCharacter::GetSingleton();
	if (!player){
		return nullptr; 
	}
	
	if (REL::Module::IsVR()){
		auto* runtimeData = player->GetVRPlayerRuntimeData();
		return &runtimeData->currentMapMarkers;
	}
	else {
		auto& runtimeData = player->GetPlayerRuntimeData();
		return &runtimeData.currentMapMarkers;
	}
}

std::vector<RE::TESObjectREFR*> GetAllMapMarkerRefs(RE::StaticFunctionTag*, int visibleFilter, int canTravelToFilter) {
    std::vector<RE::TESObjectREFR*> allMapMarkers;

    if (visibleFilter == 1 && canTravelToFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 1 && canTravelToFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 0 && canTravelToFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 0 && canTravelToFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (canTravelToFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                allMapMarkers.push_back(ref);
                            }
                        }
                    }
                }
            }
        }
    }
    else if (canTravelToFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                allMapMarkers.push_back(ref);
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                allMapMarkers.push_back(ref);
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                allMapMarkers.push_back(ref);
                            }
                        }
                    }
                }
            }
        }
    }
    else {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            allMapMarkers.push_back(ref);
                        }
                    }
                }
            }
        }
    }
    return allMapMarkers;
}

// get all map markers valid for the current world space or interior cell grid
std::vector<RE::TESObjectREFR*> GetCurrentMapMarkerRefs(RE::StaticFunctionTag*, int visibleFilter, int canTravelToFilter) {
    auto* playerMapMarkers = GetPlayerMapMarkers();

    std::vector<RE::TESObjectREFR*> allMapMarkers;

    if (!playerMapMarkers) {
        return allMapMarkers;
    }

    if (playerMapMarkers->size() == 0) {
        return allMapMarkers;
    }

    int ic = 0;
    if (visibleFilter == 1 && canTravelToFilter == 1) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                    if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                        allMapMarkers.push_back(ref);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else if (visibleFilter == 1 && canTravelToFilter == 0) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                    if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                        allMapMarkers.push_back(ref);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else if (visibleFilter == 0 && canTravelToFilter == 1) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                    if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                        allMapMarkers.push_back(ref);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else if (visibleFilter == 0 && canTravelToFilter == 0) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                    if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                        allMapMarkers.push_back(ref);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else if (canTravelToFilter == 1) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else if (canTravelToFilter == 0) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else if (visibleFilter == 1) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else if (visibleFilter == 0) {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                    allMapMarkers.push_back(ref);
                                }
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    else {
        for (auto& mapMarker : *playerMapMarkers) {
            if (mapMarker) {
                auto refPtr = mapMarker.get();
                if (refPtr) {
                    auto* ref = refPtr.get();
                    if (gfuncs::IsFormValid(ref)) {
                        auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                        if (marker) {
                            if (marker->mapData) {
                                allMapMarkers.push_back(ref);
                            }
                        }
                    }
                }
            }
            ic++;
            if (ic >= playerMapMarkers->size()) {
                break;
            }
        }
    }
    return allMapMarkers;
}

RE::TESForm* GetRefWorldSpaceOrCell(RE::TESObjectREFR* ref) {
    RE::TESForm* form = ref->GetWorldspace();
    if (!gfuncs::IsFormValid(form)) {
        form = ref->GetParentCell();
    }
    if (!gfuncs::IsFormValid(form)) {
        return nullptr;
    }
    return form;
}

RE::TESForm* GetCellOrWorldSpaceOriginForRef(RE::StaticFunctionTag*, RE::TESObjectREFR* ref) {
    if (!gfuncs::IsFormValid(ref)) {
        logger::warn("ref doesn't exist");
        return nullptr;
    }

    auto* originData = ref->extraList.GetByType<RE::ExtraStartingWorldOrCell>();
    if (!originData) {
        logger::trace("originData for ref({}) not found, getting current worldspace or cell.", gfuncs::GetFormDataString(ref));

        //origin data on a reference will only exist if it has been moved from its original worldspace or interior cell
        return GetRefWorldSpaceOrCell(ref);
    }

    if (!gfuncs::IsFormValid(originData->startingWorldOrCell)) {
        logger::trace("originData->startingWorldOrCell for ref({}) doesn't exist, getting current worldspace or cell.", gfuncs::GetFormDataString(ref));
        return GetRefWorldSpaceOrCell(ref);
    }

    return originData->startingWorldOrCell;
}

std::vector<RE::TESForm*> GetCellOrWorldSpaceOriginForRefs(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> refs){
	std::vector<RE::TESForm*> v; 
	for (auto* ref : refs){
		v.push_back(GetCellOrWorldSpaceOriginForRef(nullptr, ref));
	}
	
	return v;
}

bool SetCellOrWorldSpaceOriginForRef(RE::StaticFunctionTag*, RE::TESObjectREFR* ref, RE::TESForm* cellOrWorldSpace) {

    if (!gfuncs::IsFormValid(ref)) {
        logger::warn("ref doesn't exist");
        return false;
    }

    if (!gfuncs::IsFormValid(cellOrWorldSpace)) {
        logger::warn("cellOrWorldSpace doesn't exist");
        return false;
    }

    auto* originData = ref->extraList.GetByType<RE::ExtraStartingWorldOrCell>();
    if (!originData) {
        logger::warn("originData for ref({}) not found", gfuncs::GetFormDataString(ref));
        return false;
    }

    originData->startingWorldOrCell = cellOrWorldSpace;

	auto* player = RE::PlayerCharacter::GetSingleton();
    if (player) {
        if (IsMapMarker(nullptr, ref)) {
            RE::TESWorldSpace* newOriginWorld = static_cast<RE::TESWorldSpace*>(cellOrWorldSpace);

            if (gfuncs::IsFormValid(newOriginWorld)) {
                RE::TESWorldSpace* currentWorld = player->GetWorldspace();
                if (gfuncs::IsFormValid(currentWorld)) {
					bool inSameWorldSpace = (newOriginWorld == currentWorld);
					auto* mapMarkers = GetPlayerMapMarkers();
					if (mapMarkers) {
						//logger::info("currentMapMarkers size is {}", mapMarkers->size());

						auto refHandle = ref->GetHandle();
						auto it = std::find(mapMarkers->begin(), mapMarkers->end(), refHandle);
						bool handleInMapMarkers = it != mapMarkers->end();
						
						if (!handleInMapMarkers && inSameWorldSpace) {
							//logger::info("adding ref to currentMapMarkers");
							mapMarkers->push_back(refHandle);
						}
						else if (handleInMapMarkers && !inSameWorldSpace){
							mapMarkers->erase(it);
						}
					}
					else {
						//logger::info("currentMapMarkers not found");
					}
                }
            }
        }
    }
    logger::trace("ref({}) origin set to \n({})", gfuncs::GetFormDataString(ref),
        gfuncs::GetFormDataString(cellOrWorldSpace));

    return true;
}

bool SetMapMarkerName(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, std::string name) {
    logger::trace("Renaming map marker");
    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("mapMarker doesn't exist");
        return false;
    }

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        logger::warn("Warning, map marker list not found.");
        return false;
    }

    if (!mapMarkerData->mapData) {
        logger::warn("Warning, mapData not found.");
        return false;
    }

    if (mapMarkerData->mapData->locationName.fullName == NULL) {
        logger::warn("Warning, LocationName not found.");
        return false;
    }

    const char* cName = name.data();
    mapMarkerData->mapData->locationName.fullName = cName;
    logger::trace("New map marker name = {}", mapMarkerData->mapData->locationName.GetFullName());
    return true;
}

std::string GetMapMarkerName(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker) {
    logger::trace("Getting Marker Name");
    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("GetMapMarkerName: mapMarker doesn't exist");
        return "";
    }

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        logger::warn("GetMapMarkerName Warning, map marker list not found.");
        return "";
    }

    if (!mapMarkerData->mapData) {
        logger::warn("GetMapMarkerName Warning, mapData not found.");
        return "";
    }

    if (mapMarkerData->mapData->locationName.fullName == NULL) {
        logger::warn("GetMapMarkerName Warning, LocationName not found.");
        return "";
    }

    return std::string(mapMarkerData->mapData->locationName.GetFullName());
}

bool SetMapMarkerIconType(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, int iconType) {
    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("SetMapMarkerIconType: mapMarker doesn't exist");
        return false;
    }

    logger::trace("Setting Map Marker Type to {}", iconType);

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        logger::warn("SetMapMarkerIconType Warning, map marker extra data list not found.");
        return false;
    }

    if (!mapMarkerData->mapData) {
        logger::warn("SetMapMarkerIconType Warning, mapData not found.");
        return false;
    }

    mapMarkerData->mapData->type = static_cast<RE::MARKER_TYPE>(iconType);
    return true;
}

int GetMapMarkerIconType(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker) {
    logger::trace("Getting Map Marker Type");
    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("GetMapMarkerIconType: mapMarker doesn't exist");
        return -1;
    }

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        logger::warn("GetMapMarkerIconType Warning, map marker list not found.");
        return -1;
    }

    if (!mapMarkerData->mapData) {
        logger::warn("GetMapMarkerIconType Warning, mapData not found.");
        return -1;
    }

    return static_cast<int>(mapMarkerData->mapData->type.get());
} 

// ---------------------------------------------------------------------------------------------------------------------
// MapMarkerFramework support
// MMF (by Parapets, MIT) sends its interface to plugins listening for "MapMarkerFramework" at kDataLoaded.
// The layout below matches its include/MMF/Stubs.h, interface version 1.
// Needs JsonCpp (the same parser MMF uses, so both read the files the same way). 

namespace mmf {
	struct MarkerInfo {
		const char*  SourcePath;
		const char*  ExportName;
		const char*  ExportNameUndiscovered;
		std::int32_t VanillaMarker;
		float        IconScale;
		bool         HideFromHUD;
	};
	static_assert(sizeof(MarkerInfo) == 0x28);

	struct Interface {
		std::uint32_t interfaceVersion;
		std::uint16_t (*GetVanillaMarkerType)(RE::TESObjectREFR*);   // MMF leaves this null -- never call it
		const char*   (*GetCustomMarkerName)(RE::TESObjectREFR*);
		void          (*GetMapMarkerInfo)(RE::TESObjectREFR*, MarkerInfo*);
		void          (*GetLocalMarkerInfo)(RE::BGSLocation*, MarkerInfo*);
	};
	static_assert(sizeof(Interface) == 0x28);

	constexpr std::uint32_t kInterfaceMessage = 0;      // MMF::kMapMarkerInterface
	// The lowest type a custom MMF icon can have. Not necessarily the first custom type: that's IconTable::base,
	// the number of built-in icons in the loaded HUD, which is 67 in vanilla and more with some HUD mods.
	// MMF asserts the HUD has at least 67, so this is safe to use as a lower bound.
	constexpr int kFirstPossibleCustomIcon = 67;

	std::atomic<const Interface*> intfc{ nullptr };

	void OnMessage(SKSE::MessagingInterface::Message* a_msg) {
		if (!a_msg || a_msg->type != kInterfaceMessage || !a_msg->data) {
			return;
		}
		auto* received = static_cast<const Interface*>(a_msg->data);
		if (received->interfaceVersion < 1) {
			return;
		}
		intfc.store(received);
		logger::info("MapMarkerFramework interface v{} received", received->interfaceVersion);
	}

	// The icon name MMF's config assigns to this ref, or "".
	std::string GetConfigIconName(RE::TESObjectREFR* ref) {
		auto* i = intfc.load();
		if (!i || !i->GetCustomMarkerName || !ref) {
			return "";
		}
		return gfuncs::SafeString(i->GetCustomMarkerName(ref));
	}

	// ---------------------------------------------------------------------------------------------------------
	// Icon catalog
	//
	// MMF reads Data\MapMarkers\<plugin name>.json for every loaded plugin, in load order. Each entry in a file's
	// "iconDefinitions" that has a "name" and a "source" object becomes a custom icon, numbered 0, 1, 2... across
	// all the files. When the HUD loads, MMF adds those icons after the HUD's built-in ones, so
	// icon type = base + number, where base is the number of built-in icons (67+, more with modded HUDs).
	// Entries with an "index" and a "source" replace the art of that vanilla icon type instead.
	//
	// So: read the same files in the same order to get the names, numbers and art, then find base.
	// ---------------------------------------------------------------------------------------------------------

	// Where an icon's art is: an exported symbol in a .swf. Used to show the icon outside the map (E.G list menus).
	struct IconSource {
		std::string path;         // the .swf, relative to Data/Interface, "/" separators
		std::string exportName;   // the exported symbol in it
	};

	struct IconDef {
		std::string name;
		std::string configFile;   // e.g. "MapMarkers\\Skyrim.json"
		IconSource  source;
	};

	struct IconTable {
		std::unordered_map<std::string, int> typeByLowerName;
		std::unordered_map<int, std::string> nameByType;
		std::unordered_map<int, IconSource>  sourceByType;   // custom icons, and vanilla icons an MMF config replaced
		std::vector<std::string>             names;      // one per name, in icon type order
		std::vector<int>                     types;      // the type for each entry in names (same order and length)
		int                                  base = 0;   // first custom type
		int                                  count = 0;  // custom types are base to base + count - 1
	};

	std::mutex                          tableMutex;
	IconTable                           table;
	bool                                tableBuilt = false;
	std::vector<IconDef>                iconDefs;
	std::unordered_map<int, IconSource> vanillaSources;   // vanilla icon type -> replacement art from MMF configs
	bool                                iconDefsLoaded = false;

	// Reads a file through the game's file system, so loose files and BSA contents both work.
	std::string ReadGameFile(const std::string& path) {
		RE::BSResourceNiBinaryStream stream(path);
		if (!stream.good() || !stream.stream) {
			return "";
		}
		std::uint32_t size = stream.stream->totalSize;
		if (size == 0 || size > 16 * 1024 * 1024) {
			return "";
		}
		std::string text(size, '\0');
		if (!stream.read(text.data(), size)) {
			return "";
		}
		return text;
	}

	// Does the file exist in Data (loose or in a .bsa)?
	bool GameFileExists(const std::string& path) {
		RE::BSResourceNiBinaryStream stream(path);
		return stream.good() && stream.stream;
	}

	// MMF's default resource .swf, for "source" objects without a "path" (CoMAP's core icons are all like that):
	// [Resources] sResourceFile in Data\SKSE\Plugins\MapMarkerFramework.ini, relative to Data\MapMarkers,
	// E.G "Resources\comapresources.swf". "" if not set.
	std::string GetDefaultResourceFile() {
		static std::string resourceFile;
		static bool read = false;
		if (read) {
			return resourceFile;
		}
		read = true;

		std::ifstream in("Data/SKSE/Plugins/MapMarkerFramework.ini");
		std::string line;
		bool inResources = false;
		while (std::getline(in, line)) {
			auto start = line.find_first_not_of(" \t");
			if (start == std::string::npos || line[start] == ';' || line[start] == '#') {
				continue;
			}
			line = line.substr(start);
			if (line[0] == '[') {
				std::string section = line.substr(1, line.find(']') - 1);
				gfuncs::ConvertToLowerCase(section);
				inResources = (section == "resources");
				continue;
			}
			if (!inResources) {
				continue;
			}
			auto equals = line.find('=');
			if (equals == std::string::npos) {
				continue;
			}
			std::string key = line.substr(0, equals);
			key.erase(key.find_last_not_of(" \t") + 1);
			gfuncs::ConvertToLowerCase(key);
			if (key == "sresourcefile") {
				std::string value = line.substr(equals + 1);
				auto valueStart = value.find_first_not_of(" \t\"");
				auto valueEnd = value.find_last_not_of(" \t\r\"");
				resourceFile = valueStart == std::string::npos ? "" : value.substr(valueStart, valueEnd - valueStart + 1);
			}
		}
		logger::info("MMF icon catalog: default resource file [{}]", resourceFile);
		return resourceFile;
	}

	// An MMF "source" object -> IconSource:
	//     "source": { "path": "resources\\mymarkerart.swf", "exportNames": ["Discovered", "Undiscovered"] }
	// exportNames[0] is the discovered icon. The path is turned into a path from Data/Interface (what loadMovie in a menu
	// wants), with "/" separators. MMF's paths are relative to Data\MapMarkers (CoMAP: "Resources\x.swf" is
	// Data\MapMarkers\Resources\x.swf), but Interface\<path> and Data\<path> are looked for too. Cached by path.
	IconSource ReadSource(const Json::Value& source) {
		static std::unordered_map<std::string, std::string> resolvedPaths;   // MMF path -> path from Interface, "" = not found

		IconSource result;
		if (!source.isObject()) {
			return result;
		}

		const Json::Value& exportNames = source["exportNames"];
		if (exportNames.isArray() && exportNames.size() > 0 && exportNames[0].isString()) {
			result.exportName = exportNames[0].asString();
		}
		else if (source["exportName"].isString()) {
			result.exportName = source["exportName"].asString();
		}

		// no "path": MMF's default resource file (MapMarkerFramework.ini), relative to Data\MapMarkers like the others
		std::string path = source["path"].isString() ? source["path"].asString() : GetDefaultResourceFile();
		if (path.empty()) {
			return result;
		}
		std::replace(path.begin(), path.end(), '\\', '/');
		std::string lower = path;
		gfuncs::ConvertToLowerCase(lower);
		if (lower.starts_with("data/")) {
			path = path.substr(5);
			lower = lower.substr(5);
		}

		auto cached = resolvedPaths.find(lower);
		if (cached != resolvedPaths.end()) {
			result.path = cached->second;
			return result;
		}

		std::string resolved;
		if (lower.starts_with("interface/")) {
			resolved = path.substr(10);   // already from Data
		}
		else if (GameFileExists("MapMarkers/" + path)) {
			resolved = "../MapMarkers/" + path;   // where MMF's paths are relative to
		}
		else if (GameFileExists("Interface/" + path)) {
			resolved = path;
		}
		else if (GameFileExists(path)) {
			resolved = "../" + path;   // from Data
		}
		else {
			logger::warn("MMF icon catalog: icon art [{}] not found in Data\\MapMarkers, Data\\Interface or Data", path);
		}
		if (!resolved.empty()) {
			logger::info("MMF icon catalog: icon art [{}] -> [{}] (from Data\\Interface)", path, resolved);
		}
		resolvedPaths[lower] = resolved;
		result.path = resolved;
		return result;
	}

	// The custom icons MMF imports, in MMF's numbering order. Also fills vanillaSources.
	std::vector<IconDef> LoadIconDefs() {
		std::vector<IconDef> defs;
		vanillaSources.clear();

		auto* dataHandler = RE::TESDataHandler::GetSingleton();
		if (!dataHandler) {
			return defs;
		}

		for (auto* file : dataHandler->files) {
			if (!file) {
				continue;
			}
			std::string pluginName{ file->GetFilename() };
			if (pluginName.empty()) {
				continue;
			}
			// "Skyrim.esm" -> "MapMarkers\Skyrim.json" (same as MMF's path::replace_extension)
			auto dot = pluginName.rfind('.');
			std::string configFile = "MapMarkers\\" + (dot == std::string::npos ? pluginName : pluginName.substr(0, dot)) + ".json";

			std::string text = ReadGameFile(configFile);
			if (text.empty()) {
				continue;
			}

			// Default JsonCpp settings, like MMF: comments and trailing commas are allowed.
			Json::CharReaderBuilder builder;
			std::unique_ptr<Json::CharReader> reader{ builder.newCharReader() };
			Json::Value root;
			std::string errors;
			if (!reader->parse(text.data(), text.data() + text.size(), &root, &errors)) {
				logger::warn("MMF icon catalog: couldn't parse {}: {}", configFile, errors);
				continue;
			}
			if (!root.isObject()) {
				continue;
			}

			const Json::Value& iconDefinitions = root["iconDefinitions"];
			if (!iconDefinitions.isArray()) {
				continue;
			}

			for (const auto& def : iconDefinitions) {
				if (!def.isObject()) {
					continue;
				}
				const Json::Value& name = def["name"];
				const Json::Value& source = def["source"];

				// "index" + "source": new art for a vanilla icon type, not a new icon. Later configs win, like MMF.
				if (def["index"].isNumeric() && source.isObject()) {
					IconSource vanillaSource = ReadSource(source);
					if (!vanillaSource.path.empty() && !vanillaSource.exportName.empty()) {
						vanillaSources[def["index"].asInt()] = vanillaSource;
					}
				}

				// MMF only counts entries with a name and a source object as new icons.
				if (!name.isString() || !source.isObject()) {
					continue;
				}
				std::string nameStr = name.asString();
				if (nameStr.empty()) {
					continue;
				}
				defs.push_back({ nameStr, configFile, ReadSource(source) });
			}
		}

		logger::info("MMF icon catalog: {} custom icons and {} vanilla icon replacements defined in Data\\MapMarkers",
			defs.size(), vanillaSources.size());
		return defs;
	}

	// Base from map marker refs that an MMF config assigned an icon to: their type minus their icon's number.
	// Uses the most common answer, in case a script has changed some markers since.
	int GetBaseFromRefs(const std::unordered_map<std::string, int>& indexByName) {
		std::unordered_map<int, int> votes;   // base -> count
		{
			const auto& [allForms, lock] = RE::TESForm::GetAllForms();
			RE::BSReadLockGuard readLock(lock);

			for (auto& [id, form] : *allForms) {
				if (!gfuncs::IsFormValid(form, false, false)) {
					continue;
				}
				auto* ref = form->AsReference();
				if (!ref) {
					continue;
				}
				auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
				if (!marker || !marker->mapData) {
					continue;
				}
				std::string name = GetConfigIconName(ref);
				if (name.empty()) {
					continue;
				}
				auto it = indexByName.find(name);
				if (it == indexByName.end()) {
					continue;
				}
				int type = static_cast<int>(marker->mapData->type.underlying());
				int base = type - it->second;
				if (base >= kFirstPossibleCustomIcon) {   // otherwise MMF hasn't set this marker's icon yet
					votes[base]++;
				}
			}
		}

		int best = 0;
		int bestCount = 0;
		for (auto& [base, count] : votes) {
			if (count > bestCount) {
				best = base;
				bestCount = count;
			}
		}
		return best;
	}

	// Base from the HUD's compass marker timeline, which MMF added the icon frames to.
	// Built-in icons + custom icons = frames from "LocationMarkers" to the last used frame before "UndiscoveredMarkers".
	int GetBaseFromHud(int customIconCount) {
		auto* ui = RE::UI::GetSingleton();
		if (!ui) {
			return 0;
		}
		auto hud = ui->GetMenu<RE::HUDMenu>();
		if (!hud || !hud->uiMovie) {
			return 0;
		}
		auto* movieDef = hud->uiMovie->GetMovieDef();
		if (!movieDef) {
			return 0;
		}
		auto* resource = movieDef->GetResource("Compass Marker");
		if (!resource || resource->GetResourceType() != RE::GFxResource::ResourceType::kSpriteDef) {
			return 0;
		}
		auto* sprite = static_cast<RE::GFxSpriteDef*>(resource);

		std::int32_t first = 0;
		std::int32_t undiscovered = 0;
		if (!sprite->GetLabeledFrame("LocationMarkers", first, false) ||
			!sprite->GetLabeledFrame("UndiscoveredMarkers", undiscovered, false) ||
			undiscovered <= first) {
			return 0;
		}

		// Modded HUDs can leave empty frames before "UndiscoveredMarkers"; skip back over them like MMF does.
		std::int32_t last = undiscovered - 1;
		while (last > first + 66 && last < sprite->frameCount && !sprite->frames[last].data) {
			last--;
		}

		int total = last - first + 1;
		int base = total - customIconCount;
		return base >= kFirstPossibleCustomIcon ? base : 0;
	}

	bool BuildIconTable(IconTable& out) {
		if (!iconDefsLoaded) {
			iconDefs = LoadIconDefs();
			iconDefsLoaded = true;
		}

		// vanilla icon replacements don't need base
		for (auto& [index, source] : vanillaSources) {
			out.sourceByType[index] = source;
		}

		if (iconDefs.empty()) {
			return true;   // no custom icons to find
		}

		// MMF keeps the last definition's number for a duplicate name.
		std::unordered_map<std::string, int> indexByName;
		for (int i = 0; i < static_cast<int>(iconDefs.size()); i++) {
			indexByName[iconDefs[i].name] = i;
		}

		int refBase = GetBaseFromRefs(indexByName);
		int hudBase = GetBaseFromHud(static_cast<int>(iconDefs.size()));
		if (refBase && hudBase && refBase != hudBase) {
			logger::warn("MMF icon catalog: base icon type from map markers ({}) and from the HUD ({}) differ, using {}",
				refBase, hudBase, hudBase);
		}
		// Prefer the HUD: it's MMF's own layout. Map markers can have had their icon changed by scripts and saves.
		// Markers are the fallback for when a HUD mod (e.g. Infinity UI) replaced the compass marker resource.
		int base = hudBase ? hudBase : refBase;
		if (!base) {
			return false;   // MMF hasn't added its icons yet (it does when the HUD loads). Try again next time.
		}

		out.base = base;
		out.count = static_cast<int>(iconDefs.size());
		for (int i = 0; i < static_cast<int>(iconDefs.size()); i++) {
			out.nameByType[base + i] = iconDefs[i].name;
			out.sourceByType[base + i] = iconDefs[i].source;
		}
		for (auto& [name, index] : indexByName) {
			std::string lower = name;
			gfuncs::ConvertToLowerCase(lower);
			out.typeByLowerName[lower] = base + index;   // if two names differ only by case, the later one wins
		}
		for (int i = 0; i < static_cast<int>(iconDefs.size()); i++) {
			std::string lower = iconDefs[i].name;
			gfuncs::ConvertToLowerCase(lower);
			if (out.typeByLowerName[lower] == base + i) {
				out.names.push_back(iconDefs[i].name);
				out.types.push_back(base + i);
			}
		}

		logger::info("MMF icon catalog: {} icons, types {} to {} (base from {})", out.names.size(), base,
			base + static_cast<int>(iconDefs.size()) - 1, hudBase ? "HUD" : "map markers");
		return true;
	}

	// A copy of the icon table, built on first use once MMF has added its icons.
	IconTable GetIconTable() {
		IconTable result;
		if (!intfc.load()) {
			return result;
		}

		tableMutex.lock();
		if (!tableBuilt) {
			IconTable built;
			if (BuildIconTable(built)) {
				table = std::move(built);
				tableBuilt = true;
			}
		}
		result = table;
		tableMutex.unlock();
		return result;
	}

	int GetIconType(std::string iconName) {
		gfuncs::ConvertToLowerCase(iconName);
		auto icons = GetIconTable();
		auto it = icons.typeByLowerName.find(iconName);
		return it != icons.typeByLowerName.end() ? it->second : -1;
	}

	std::string GetIconName(int iconType) {
		if (iconType < kFirstPossibleCustomIcon) {
			return "";
		}
		auto icons = GetIconTable();
		auto it = icons.nameByType.find(iconType);
		return it != icons.nameByType.end() ? it->second : "";
	}
}

bool IsMapMarkerFrameworkInstalled(RE::StaticFunctionTag*) {
	return mmf::intfc.load() != nullptr;
}

int GetNumOfMapMarkerFrameworkIcons(RE::StaticFunctionTag*) {
	return mmf::GetIconTable().types.size();
}

std::string GetMapMarkerFrameworkIconTypeName(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker) {
	int type = GetMapMarkerIconType(nullptr, mapMarker);
	return type < 0 ? "" : mmf::GetIconName(type);
}

std::vector<std::string> GetMapMarkerFrameworkIconTypeNames(RE::StaticFunctionTag*) {
	return mmf::GetIconTable().names;
}

int GetMapMarkerFrameworkIconType(RE::StaticFunctionTag*, std::string iconName) {
	return iconName.empty() ? -1 : mmf::GetIconType(iconName);
}

// The icon types of GetMapMarkerFrameworkIconTypeNames, in the same order: types[i] is the type of names[i].
std::vector<int> GetMapMarkerFrameworkIconTypes(RE::StaticFunctionTag*) {
	return mmf::GetIconTable().types;
}

bool SetMapMarkerFrameworkIconType(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, std::string iconName) {
	if (!mmf::intfc.load()) {
		logger::warn("MapMarkerFramework isn't installed");
		return false;
	}
	int type = mmf::GetIconType(iconName);
	if (type < 0) {
		logger::warn("MMF icon [{}] not found", iconName);
		return false;
	}
	return SetMapMarkerIconType(nullptr, mapMarker, type);
}

//get all map markers added by MapMarkerFramework 
 std::vector<RE::TESObjectREFR*> GetAllMapMarkerFrameworkRefs(RE::StaticFunctionTag*, int visibleFilter, int canTravelToFilter) {
	std::vector<RE::TESObjectREFR*> allMapMarkers;

	auto icons = mmf::GetIconTable();   // build / copy once, outside the forms lock
	if (icons.nameByType.empty()) {
		return allMapMarkers;
	}
	auto isMmfIcon = [&](RE::MapMarkerData* data) {
		return icons.nameByType.contains(static_cast<int>(data->type.get()));
	};

    if (visibleFilter == 1 && canTravelToFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
									//int type = static_cast<int>(marker->mapData->type.get());
									if (isMmfIcon(marker->mapData)){
                                    	allMapMarkers.push_back(ref);
									}
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 1 && canTravelToFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                    //int type = static_cast<int>(marker->mapData->type.get());
									if (isMmfIcon(marker->mapData)){
                                    	allMapMarkers.push_back(ref);
									}
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 0 && canTravelToFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                    //int type = static_cast<int>(marker->mapData->type.get());
									if (isMmfIcon(marker->mapData)){
                                    	allMapMarkers.push_back(ref);
									}
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 0 && canTravelToFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                    //int type = static_cast<int>(marker->mapData->type.get());
									if (isMmfIcon(marker->mapData)){
                                    	allMapMarkers.push_back(ref);
									}
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    else if (canTravelToFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == true) {
                                //int type = static_cast<int>(marker->mapData->type.get());
								if (isMmfIcon(marker->mapData)){
									allMapMarkers.push_back(ref);
								}
                            }
                        }
                    }
                }
            }
        }
    }
    else if (canTravelToFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo) == false) {
                                //int type = static_cast<int>(marker->mapData->type.get());
								if (isMmfIcon(marker->mapData)){
									allMapMarkers.push_back(ref);
								}
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 1) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == true && !ref->IsDisabled()) {
                                //int type = static_cast<int>(marker->mapData->type.get());
								if (isMmfIcon(marker->mapData)){
									allMapMarkers.push_back(ref);
								}
                            }
                        }
                    }
                }
            }
        }
    }
    else if (visibleFilter == 0) {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            if (marker->mapData->flags.any(RE::MapMarkerData::Flag::kVisible) == false || ref->IsDisabled()) {
                                //int type = static_cast<int>(marker->mapData->type.get());
								if (isMmfIcon(marker->mapData)){
									allMapMarkers.push_back(ref);
								}
                            }
                        }
                    }
                }
            }
        }
    }
    else {
        const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
        for (auto& [id, form] : *allForms) {
            if (gfuncs::IsFormValid(form, false, false)) {
                auto* ref = form->AsReference();
                if (gfuncs::IsFormValid(ref)) {
                    auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    if (marker) {
                        if (marker->mapData) {
                            //int type = static_cast<int>(marker->mapData->type.get());
							if (isMmfIcon(marker->mapData)){
								allMapMarkers.push_back(ref);
							}
                        }
                    }
                }
            }
        }
    }
    return allMapMarkers;
}

std::string GetMapMarkerIconTypeStringCpp(RE::TESObjectREFR* mapMarker, bool checkIsValid = false) {
	if (checkIsValid){
		if (!gfuncs::IsFormValid(mapMarker)) {
			// logger::warn("GetMapMarkerIconType: mapMarker doesn't exist");
			return "";
		}
	}

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        // logger::warn("GetMapMarkerIconType Warning, map marker list not found.");
        return "";
    }

    if (!mapMarkerData->mapData) {
        // logger::warn("GetMapMarkerIconType Warning, mapData not found.");
        return "";
    }

	auto type = mapMarkerData->mapData->type.get();
	std::string s = static_cast<std::string>(magic_enum::enum_name(type));
	return !s.empty() ? s : mmf::GetIconName(static_cast<int>(type));   // MMF custom icon
} 

std::string GetMapMarkerIconTypeString(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker) {
    logger::trace("Getting Map Marker Type");
    if (!gfuncs::IsFormValid(mapMarker)) {
        logger::warn("GetMapMarkerIconType: mapMarker doesn't exist");
        return "";
    }

    auto* mapMarkerData = mapMarker->extraList.GetByType<RE::ExtraMapMarker>();

    if (!mapMarkerData) {
        logger::warn("GetMapMarkerIconType Warning, map marker list not found.");
        return "";
    }

    if (!mapMarkerData->mapData) {
        logger::warn("GetMapMarkerIconType Warning, mapData not found.");
        return "";
    }

	auto type = mapMarkerData->mapData->type.get();
	std::string s = static_cast<std::string>(magic_enum::enum_name(type));
	return !s.empty() ? s : mmf::GetIconName(static_cast<int>(type));   // MMF custom icon
} 

std::vector<std::string> GetMapMarkerIconTypeStrings(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers) {
	std::vector<std::string> v;
	if (mapMarkers.size() == 0){
		return v;
	}
	
    for (auto* marker : mapMarkers){
		v.push_back(GetMapMarkerIconTypeString(nullptr, marker));
	}
	
	return v;
} 

std::string GetMapMarkerIconTypeStringInt(RE::StaticFunctionTag*, int iconType){
	RE::MARKER_TYPE type = static_cast<RE::MARKER_TYPE>(iconType);
	std::string s = static_cast<std::string>(magic_enum::enum_name(type));
	return !s.empty() ? s : mmf::GetIconName(static_cast<int>(type));   // MMF custom icon
}

std::vector<std::string> GetMapMarkerIconTypeStringInts(RE::StaticFunctionTag*, std::vector<int> iconTypes){
	std::vector<std::string> v; 
	for (int type : iconTypes){
		v.push_back(GetMapMarkerIconTypeStringInt(nullptr, type));
	}
	
	return v;
}

int GetMapMarkerIconTypeInt(RE::StaticFunctionTag*, std::string iconString){
	auto result = magic_enum::enum_cast<RE::MARKER_TYPE>(iconString, magic_enum::case_insensitive);
	if (result){
		return static_cast<int>(result.value());
	}
	
	return iconString.empty() ? -1 : mmf::GetIconType(iconString);
}

std::vector<int> GetMapMarkerIconTypeInts(RE::StaticFunctionTag*, std::vector<std::string> iconStrings){
	std::vector<int> v;
	if (iconStrings.size() == 0){
		return v;
	}
	
	for (std::string icon : iconStrings){
		v.push_back(GetMapMarkerIconTypeInt(nullptr, icon));
	}
	
	return v;
}

bool SetMapMarkerIconTypeString(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, std::string iconString){
	int iType = GetMapMarkerIconTypeInt(nullptr, iconString);
	if (iType == -1){
		return false;
	}
	
	return SetMapMarkerIconType(nullptr, mapMarker, iType);
}


struct MapMarkerSortEntry {
	RE::TESObjectREFR* ref = nullptr;
	bool               valid = false;
	std::string        name = "";
	int                iconType = -1;
	std::string        origin = "";
};

//reads the sort values directly so non-markers don't spam GetMapMarkerName / GetMapMarkerIconType warnings
MapMarkerSortEntry GetMapMarkerSortEntry(RE::TESObjectREFR* ref, bool needOrigin) {
	MapMarkerSortEntry entry;
	entry.ref = ref;
	entry.valid = gfuncs::IsFormValid(ref);
	if (!entry.valid) {
		return entry;
	}

	auto* marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
	
	if (marker) {
		if (marker->mapData){
			const char* name = marker->mapData->locationName.GetFullName();
			entry.name = name ? name : "";
			entry.iconType = static_cast<int>(marker->mapData->type.get());
		}
	}

	if (needOrigin) {
		if (auto* origin = GetCellOrWorldSpaceOriginForRef(nullptr, ref)) {
			const char* originName = origin->GetName();
			entry.origin = originName ? originName : "";
		}
	}
	return entry;
}

//For all sort options: -1 = unsorted, 0 = ascending, 1 = descending.
//iconTypeSort and OriginSort group the markers; nameSort orders them within each group.
//Only one of iconTypeSort / OriginSort can be used. If both are set, iconTypeSort wins.
//Example: nameSort 0, iconTypeSort 1 ->
//  iconType 66: MarkerA, MarkerB
//  iconType 65: MarkerA, MarkerB ...
//Names compare case-insensitively. Markers that keep the same position keep their input order.
//None / invalid refs go to the end.
std::vector<RE::TESObjectREFR*> SortMapMarkers(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers, int nameSort, int iconTypeSort, int OriginSort) {
		
	auto normalize = [](int sort) { return (sort == 0 || sort == 1) ? sort : -1; };
	nameSort = normalize(nameSort);
	iconTypeSort = normalize(iconTypeSort);
	OriginSort = normalize(OriginSort);

	if (iconTypeSort != -1 && OriginSort != -1) {
		logger::warn("can't sort by both icon type and origin, using icon type only");
		OriginSort = -1;
	}

	if (nameSort == -1 && iconTypeSort == -1 && OriginSort == -1) {
		return mapMarkers;
	}

	std::vector<MapMarkerSortEntry> entries;
	entries.reserve(mapMarkers.size());
	for (auto* ref : mapMarkers) {
		entries.push_back(GetMapMarkerSortEntry(ref, OriginSort != -1));
	}

	auto compareStrings = [](const std::string& a, const std::string& b) {
		return _stricmp(a.c_str(), b.c_str());
	};

	std::stable_sort(entries.begin(), entries.end(), [&](const MapMarkerSortEntry& a, const MapMarkerSortEntry& b) {
		//invalid refs last
		if (a.valid != b.valid) {
			return a.valid;
		}
		if (!a.valid) {
			return false;
		}

		//group first: icon type or origin
		if (iconTypeSort != -1 && a.iconType != b.iconType) {
			return iconTypeSort == 0 ? a.iconType < b.iconType : a.iconType > b.iconType;
		}
		if (OriginSort != -1) {
			const int c = compareStrings(a.origin, b.origin);
			if (c != 0) {
				return OriginSort == 0 ? c < 0 : c > 0;
			}
		}

		//then name within the group
		if (nameSort != -1) {
			const int c = compareStrings(a.name, b.name);
			if (c != 0) {
				return nameSort == 0 ? c < 0 : c > 0;
			}
		}
		return false;
	});

	std::vector<RE::TESObjectREFR*> sorted;
	sorted.reserve(entries.size());
	for (auto& entry : entries) {
		sorted.push_back(entry.ref);
	}
	return sorted;
}

std::vector<RE::TESObjectREFR*> FilterMapMarkersByIconType(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers, std::vector<int> iconTypes, bool matches){
	std::vector<RE::TESObjectREFR*> v; 
	if (iconTypes.empty() || mapMarkers.empty()){
		return v;
	}
	
	if (matches){
		for (auto* marker : mapMarkers){
			int type = GetMapMarkerIconType(nullptr, marker);
			if (std::find(iconTypes.begin(), iconTypes.end(), type) != iconTypes.end()){
				v.push_back(marker);
			}
		}
	}
	else {
		for (auto* marker : mapMarkers){
			int type = GetMapMarkerIconType(nullptr, marker);
			if (std::find(iconTypes.begin(), iconTypes.end(), type) == iconTypes.end()){
				v.push_back(marker);
			}
		}
	}
	
	return v;
}

std::vector<RE::TESObjectREFR*> FilterMapMarkersByOrigin(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers, std::vector<RE::TESForm*> origins, bool matches){
	std::vector<RE::TESObjectREFR*> v; 
	if (origins.empty() || mapMarkers.empty()){
		return v;
	}
	
	if (matches){
		for (auto* marker : mapMarkers){
			RE::TESForm* origin = GetCellOrWorldSpaceOriginForRef(nullptr, marker);
			if (std::find(origins.begin(), origins.end(), origin) != origins.end()){
				v.push_back(marker);
			}
		}
	}
	else {
		for (auto* marker : mapMarkers){
			RE::TESForm* origin = GetCellOrWorldSpaceOriginForRef(nullptr, marker);
			if (std::find(origins.begin(), origins.end(), origin) == origins.end()){
				v.push_back(marker);
			}
		}
	}
	return v;
}

std::vector<std::string> GetMapMarkerNames(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers){
	std::vector<std::string> v;
	if (mapMarkers.empty()){
		return v;
	}
	
	for (auto* marker : mapMarkers){
		v.push_back(GetMapMarkerName(nullptr, marker));
	}
	
	return v;
}

std::vector<int> GetMapMarkerIconTypes(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers){
	std::vector<int> v;
	if (mapMarkers.empty()){
		return v;
	}
	
	for (auto* marker : mapMarkers){
		v.push_back(GetMapMarkerIconType(nullptr, marker));
	}
	
	return v;
}

bool ShouldAddToPlayerMapMarkers(RE::TESObjectREFR* objRef) {
	auto* player = RE::PlayerCharacter::GetSingleton();
	
	if (player){
		RE::TESWorldSpace* playerWorldSpace = player->GetWorldspace();
		if (objRef->GetWorldspace() == playerWorldSpace && playerWorldSpace != nullptr) { 
			return true;
		} 
	}
	
	RE::TESObjectCELL* objCell = objRef->GetParentCell();
	if (gfuncs::IsFormValid(objCell)){
		if (objCell->IsAttached()){
			return true;
		}
	} 
	
	return false;
}

std::string GetNiPoint3String(RE::NiPoint3 point){
	return std::format("x [{}] y[{}] z[{}]",
		point.x,
		point.y,
		point.z
	);
}

// get the map marker currently highlighted in the map menu, if any.
// will return none if the "do you want to fast travel" menu is open.
RE::TESObjectREFR* GetHighlightedMapMarker(RE::StaticFunctionTag*) {
	auto* ui = RE::UI::GetSingleton();
    if (!ui) {
        return nullptr;
    }
	
	if (!ui->IsMenuOpen(RE::MapMenu::MENU_NAME) ){
		return nullptr;
	}
	
    RE::GPtr<RE::MapMenu> menu = ui->GetMenu<RE::MapMenu>();
    if (!menu) {
        return nullptr;
    }
	
    std::int32_t index = -1;
	int size = 0;
    RE::BSTArray<RE::MapMenuMarker>* markers = nullptr;
	bool localMapOpen = false;
	
	if (REL::Module::IsVR()) {
		auto* data = menu->GetVRRuntimeData();
		if (data){
			RE::LocalMapMenu* localMapMenu = &data->localMapMenu; 
			if (localMapMenu){ 
				auto* localData = &localMapMenu->GetRuntimeData();
				if (localData){
					if (localData->showingMap){
						localMapOpen = true;
						index = localData->selectedMarker;
						markers = &localMapMenu->mapMarkers;  
						if (markers){
							size = markers->size();
						}
						// logger::info("localMapMenu showing. Index[{}] markers size[{}]", index, size);
					}
				}
			} 
		}
		
		if (!localMapOpen){
			if (auto* rd = menu->GetRuntimeData2()) {
				index = rd->selectedMarker;
				markers = &rd->mapMarkers;
				if (markers){
					size = markers->size();
				}
				// logger::info("localMapMenu not showing. Index[{}] markers size[{}]", index, size);
			}
		}
	} 
	else { 
		auto* data = menu->GetRuntimeData();
		if (data){
			RE::LocalMapMenu* localMapMenu = &data->localMapMenu; 
			if (localMapMenu){ 
				auto* localData = &localMapMenu->GetRuntimeData();
				if (localData){
					if (localData->showingMap){
						localMapOpen = true;
						index = localData->selectedMarker;
						markers = &localMapMenu->mapMarkers;  
						if (markers){
							size = markers->size();
						}
						// logger::info("localMapMenu showing. Index[{}] markers size[{}]", index, size);
					}
				}
			} 
		}
		
		if (!localMapOpen){
			if (auto* rd = menu->GetRuntimeData2()) {
				index = rd->selectedMarker;
				markers = &rd->mapMarkers;
				if (markers){
					size = markers->size();
				}
				// logger::info("localMapMenu not showing. Index[{}] markers size[{}]", index, size);
			}
		}
	}

    if (size == 0 || index < 0 || index >= size) {
        return nullptr;   // nothing selected
    }
	
	RE::RefHandle handle = (*markers)[index].ref; 
	if (handle){
		RE::TESObjectREFR* ref = gfuncs::GetRefFromHandle(handle);
		if (gfuncs::IsFormValid(ref)){
			return ref;
		}
	}
	
	return nullptr;
}

bool CreateMapMarker(RE::StaticFunctionTag*, RE::TESObjectREFR* objRef, std::string name, int iconType, bool visible, bool canTravelTo) {
    if (!gfuncs::IsFormValid(objRef)) {
        logger::warn("objRef invalid");
        return false;
    }

    bool newMarkerCreated = false;
    auto* marker = objRef->extraList.GetByType<RE::ExtraMapMarker>();
    if (!marker) {
        marker = RE::BSExtraData::Create<RE::ExtraMapMarker>();
        if (!marker) { 
			logger::warn("Couldn't create ExtraMapMarker"); 
			return false; 
		}
        newMarkerCreated = true;
    }

    if (!marker->mapData) {
        // Create() only zeroes the block and installs the vtable -- the game's
        // ctor never runs, so mapData is null and it's ours to allocate.
        // Use the game allocator so the engine can free it on cell unload/save.
        auto* data = RE::calloc<RE::MapMarkerData>(1);
        if (!data) { 
			logger::warn("Couldn't create MapMarkerData"); 
			return false; 
		}
		
		//was for testing if extraList.RemoveByType in DestroyMapMarker was deleting MapMarkerData. 
		//It was, so no need to use RE::free(marker->mapData) in the DestroyMapMarker function.
		// logger::debug("MapMarkerData alloc[{}]", static_cast<void*>(data));
		
        // TESFullName has virtuals and no ctor ran, so install its vtable by
        // hand or the game calls through a null vptr on the first name read.
        REL::Relocation<std::uintptr_t> fullNameVtbl{ RE::TESFullName::VTABLE[0] };
        *reinterpret_cast<std::uintptr_t*>(data) = fullNameVtbl.address();

        marker->mapData = data;
    }

    marker->mapData->locationName.fullName = name;
	marker->mapData->type = static_cast<RE::MARKER_TYPE>(iconType);
	marker->mapData->SetVisible(visible);
	if (canTravelTo) {
		marker->mapData->flags.set(RE::MapMarkerData::Flag::kCanTravelTo);
	}
	else {
		marker->mapData->flags.reset(RE::MapMarkerData::Flag::kCanTravelTo);
	}
	
    if (newMarkerCreated) { 
		objRef->extraList.Add(marker); 
	}

	//map markers must have an origin to be visible on the map
	if (!GetCellOrWorldSpaceOriginForRef(nullptr, objRef)){
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (player){
			RE::TESForm* origin = player->GetWorldspace(); 
			if (!gfuncs::IsFormValid(origin)){
				origin = player->GetParentCell();
			}
			if (gfuncs::IsFormValid(origin)){
				SetCellOrWorldSpaceOriginForRef(nullptr, objRef, origin);
			}
		}
	}
	
	if (ShouldAddToPlayerMapMarkers(objRef)) {
    	auto* playerMapMarkers = GetPlayerMapMarkers();
    	if (playerMapMarkers) { 
			if (playerMapMarkers->size() > 0){
				RE::ObjectRefHandle handle = objRef->GetHandle();
				bool handleFound = false;
				for (auto& mapMarker : *playerMapMarkers) {
					if (mapMarker == handle){
						handleFound = true; 
						break;
					}
				}
				
				if (!handleFound){
					playerMapMarkers->push_back(handle);
				}
			}
		}
	}
	
    logger::info("marker on [{}] name[{}] type[{}]", gfuncs::GetFormDataString(objRef), name, iconType);
                 
    return true;
}

bool DestroyMapMarker(RE::StaticFunctionTag*, RE::TESObjectREFR* objRef) {
    if (!gfuncs::IsFormValid(objRef)) {
        logger::warn("objRef invalid");
        return false;
    }

    auto* marker = objRef->extraList.GetByType<RE::ExtraMapMarker>();
    if (!marker) {
        logger::debug("no ExtraMapMarker on ref {}", gfuncs::GetFormNameAndId(objRef));
        return false;
    }

    // hide first, so anything reading the list this frame sees it gone
    if (marker->mapData) {
        marker->mapData->flags.reset(RE::MapMarkerData::Flag::kVisible,
                                     RE::MapMarkerData::Flag::kCanTravelTo);
    }
	
	auto* playerMapMarkers = GetPlayerMapMarkers();
	
    // drop the handle from the player's marker array
    if (playerMapMarkers) {
		if (playerMapMarkers->size() > 0){
			const auto handle = objRef->GetHandle();
			for (std::uint32_t i = 0; i < playerMapMarkers->size(); i++) {
				if ((*playerMapMarkers)[i] == handle) {
					playerMapMarkers->erase(playerMapMarkers->begin() + i);
					break;
				}
			} 
		}
    }
	
    return objRef->extraList.RemoveByType(RE::ExtraDataType::kMapMarker); ;
} 

// colors ================================================================================================================================================
// Map marker icon colors for the world map.
//
// How the map menu shows markers (map.swf, Map/MapMenu.as):
//   - the game fills MapMenu.MarkerData and calls SetNumMarkers / CreateMarkers, which attaches one clip per marker:
//     MarkerContainer["Marker" + i]   (SkyUI's map.swf: _markerContainer, same clip names)
//   - i is the marker's index in the C++ MapMenu::mapMarkers array, so the ref <-> clip match comes from there.
//   - CreateMarkers makes 10 clips per frame, and the list is rebuilt when another menu closes on top of the map.
//
// So colors are applied from a MapMenu::AdvanceMovie hook: every few frames, once the markers are created, each colored
// ref's clip gets a Color.setTransform. The clip remembers the color it has (_dbIconColor), so nothing is redone
// unless the clip was recreated or the color changed.
//
// The HUD compass is handled further down (ApplyCompassColors).
//
// Colors are kept in memory only (not in the save). Set them again on game load, like names and icons.

namespace MapMarkerColors {
	struct IconColor {
		std::uint32_t rgb = 0;   // 0xRRGGBB
		int           mode = 0;  // 0 = tint (multiplies the icon's colors, keeps its shading), 1 = solid (one flat color)

		// rgb + mode in one number, stored on the clip, so a mode change counts as a change too
		double Value() const { return static_cast<double>(rgb) + mode * 16777216.0; }
	};

	std::mutex colorsMutex;
	std::optional<IconColor> defaultColor; // used by map markers that have no ref or icon type color
	std::unordered_map<RE::FormID, IconColor> colors; // ref FormID -> color
	
	struct TypeColor {
		std::string iconType;   // as passed in, E.G "kCity", used to look up the type
		IconColor   color;
	};
	std::unordered_map<std::string, TypeColor>   typeColors;   // lower case icon type string -> color
	std::atomic<std::uint32_t>                   colorsRevision{ 1 };   // +1 on every change; the map and the compass each keep the last one they used

	constexpr int kFramesBetweenChecks = 10;
	constexpr const char* kAppliedMember = "_dbIconColor";
	constexpr const char* kContainerMember = "_dbIconColorsSet";   // on the map's marker container, to notice a rebuild

	struct ColorsCopy {
		std::unordered_map<RE::FormID, IconColor> refs;
		std::unordered_map<int, IconColor>        types;      // icon type int -> color
		std::optional<IconColor>                  fallback;   // the default color

		bool empty() const { return refs.empty() && types.empty() && !fallback; }

		// isLocationMarker: the entry is a map marker with an icon type, not a quest target, door or player marker.
		// Only those get the default color.
		const IconColor* Find(RE::FormID id, int type, bool isLocationMarker) const {
			if (auto it = refs.find(id); it != refs.end()) {
				return &it->second;
			}
			if (auto it = types.find(type); it != types.end()) {
				return &it->second;
			}
			if (isLocationMarker && fallback) {
				return &*fallback;
			}
			return nullptr;
		}
	};

	// Copies the colors and turns the icon type strings into ints. Done at apply time, not when the color is set,
	// because MMF icon types aren't known until the HUD has loaded.
	ColorsCopy GetColors() {
		ColorsCopy copy;
		std::unordered_map<std::string, TypeColor> typeStrings;
		colorsMutex.lock();
		copy.refs = colors;
		copy.fallback = defaultColor;
		typeStrings = typeColors;
		colorsMutex.unlock();

		// uses the string as it was passed in: the vanilla type names ("kCity") may only match with their own case
		for (auto& [lowerType, typeColor] : typeStrings) {
			int type = GetMapMarkerIconTypeInt(nullptr, typeColor.iconType);
			if (type >= 0) {
				copy.types[type] = typeColor.color;
			}
			// logger::debug("map marker icon colors: icon type [{}] = {}, color {:06X}", typeColor.iconType, type, typeColor.color.rgb);
		}
		return copy;
	}

	// ---- Flash helpers ----

	// MapMenu's runtime data moved in VR; mapMarkers and mapMovie are in both versions.
	bool GetMapData(RE::MapMenu* menu, RE::BSTArray<RE::MapMenuMarker>*& markers, RE::GFxValue*& mapMovie) {
		if (REL::Module::IsVR()) {
			auto* data = menu->GetVRRuntimeData2();
			if (!data) {
				return false;
			}
			markers = &data->mapMarkers;
			mapMovie = &data->mapMovie;
		}
		else {
			auto* data = menu->GetRuntimeData2();
			if (!data) {
				return false;
			}
			markers = &data->mapMarkers;
			mapMovie = &data->mapMovie;
		}
		return mapMovie->IsObject();
	}

	bool GetMarkerContainer(RE::GFxValue& mapMovie, RE::GFxValue& container) {
		if (mapMovie.GetMember("MarkerContainer", &container) && container.IsDisplayObject()) {
			return true;   // vanilla map.swf
		}
		return mapMovie.GetMember("_markerContainer", &container) && container.IsDisplayObject();   // SkyUI map.swf
	}

	// The icon part of the marker clip, so the name label isn't colored. Falls back to the whole marker clip.
	RE::GFxValue GetIconClip(RE::GFxValue& markerClip) {
		RE::GFxValue icon;
		if (markerClip.GetMember("IconClip", &icon) && icon.IsDisplayObject()) {
			return icon;
		}
		return markerClip;
	}

	// Color.setTransform on the clip. color == nullptr puts it back to normal.
	void SetClipColor(RE::GFxMovieView* movie, RE::GFxValue& clip, const IconColor* color) {
		RE::GFxValue colorObj;
		movie->CreateObject(&colorObj, "Color", &clip, 1);
		if (!colorObj.IsObject()) {
			return;
		}

		double r = 100, g = 100, b = 100;   // multiply, in percent
		double rb = 0, gb = 0, bb = 0;      // offset, 0 - 255
		if (color) {
			double red = (color->rgb >> 16) & 0xFF;
			double green = (color->rgb >> 8) & 0xFF;
			double blue = color->rgb & 0xFF;
			if (color->mode == 1) {
				r = g = b = 0;
				rb = red;
				gb = green;
				bb = blue;
			}
			else {
				r = red * 100.0 / 255.0;
				g = green * 100.0 / 255.0;
				b = blue * 100.0 / 255.0;
			}
		}

		RE::GFxValue transform;
		movie->CreateObject(&transform);
		transform.SetMember("ra", r);
		transform.SetMember("ga", g);
		transform.SetMember("ba", b);
		transform.SetMember("aa", 100.0);
		transform.SetMember("rb", rb);
		transform.SetMember("gb", gb);
		transform.SetMember("bb", bb);
		transform.SetMember("ab", 0.0);
		colorObj.Invoke("setTransform", nullptr, &transform, 1);

		if (color) {
			clip.SetMember(kAppliedMember, color->Value());
		}
		else {
			clip.DeleteMember(kAppliedMember);
		}
	}

	// ---- world map ----

	// Marker clip index -> color value it has, for the current marker clips. Only used on the UI thread.
	std::unordered_map<std::uint32_t, double> mapAppliedByIndex;

	// Returns false if the markers are still being created, so it's tried again next frame.
	// force: go through all markers (colors changed). Without it, only a rebuilt marker list is colored.
	bool ApplyColors(RE::MapMenu* mapMenu, bool force) {
		RE::BSTArray<RE::MapMenuMarker>* markers = nullptr;
		RE::GFxValue* mapMovie = nullptr;
		if (!mapMenu->uiMovie || !GetMapData(mapMenu, markers, mapMovie)) {
			return true;
		}

		// wait until all marker clips exist
		RE::GFxValue creating;
		if (mapMovie->Invoke("GetCreatingMarkers", &creating) && creating.IsBool() && creating.GetBool()) {
			return false;
		}

		RE::GFxValue container;
		if (!GetMarkerContainer(*mapMovie, container)) {
			return true;
		}

		// SetNumMarkers replaces the container with a new one when the list is rebuilt: its clips have no colors yet
		if (!container.HasMember(kContainerMember)) {
			mapAppliedByIndex.clear();
			container.SetMember(kContainerMember, true);
			force = true;
		}
		if (!force) {
			return true;
		}

		ColorsCopy wanted = GetColors();
		if (wanted.empty() && mapAppliedByIndex.empty()) {
			return true;
		}

		for (std::uint32_t i = 0; i < markers->size(); i++) {
			const auto& marker = (*markers)[i];

			const IconColor* color = nullptr;
			if (!wanted.empty()) {
				// the ref's own map data for the icon type: MapMenuMarker::type isn't always the icon type
				RE::FormID id = 0;
				int type = -1;
				bool isLocationMarker = false;
				if (auto ref = RE::TESObjectREFR::LookupByHandle(marker.ref)) {
					id = ref->GetFormID();
					if (auto* extra = ref->extraList.GetByType<RE::ExtraMapMarker>(); extra && extra->mapData) {
						type = static_cast<int>(extra->mapData->type.underlying());
						isLocationMarker = true;
					}
				}
				if (type < 0) {
					type = static_cast<int>(marker.type);
				}
				color = wanted.Find(id, type, isLocationMarker);
			}

			auto appliedIt = mapAppliedByIndex.find(i);
			if (!color && appliedIt == mapAppliedByIndex.end()) {
				continue;   // no color, never had one
			}
			if (color && appliedIt != mapAppliedByIndex.end() && appliedIt->second == color->Value()) {
				continue;   // already has this color
			}

			RE::GFxValue markerClip;
			std::string clipName = "Marker" + std::to_string(i);
			if (!container.GetMember(clipName.c_str(), &markerClip) || !markerClip.IsDisplayObject()) {
				continue;
			}
			RE::GFxValue iconClip = GetIconClip(markerClip);

			SetClipColor(mapMenu->uiMovie.get(), iconClip, color);
			if (color) {
				mapAppliedByIndex[i] = color->Value();
			}
			else {
				mapAppliedByIndex.erase(i);
			}
		}
		return true;
	}

	struct AdvanceMovieHook {
		static void thunk(RE::MapMenu* mapMenu, float a_interval, std::uint32_t a_currentTime) {
			func(mapMenu, a_interval, a_currentTime);

			static int frame = 0;
			static bool pending = false;
			static std::uint32_t lastRevision = 0;
			std::uint32_t revision = colorsRevision.load();
			if (revision != lastRevision) {
				lastRevision = revision;
				pending = true;
			}
			if (pending || ++frame >= kFramesBetweenChecks) {
				frame = 0;
				if (ApplyColors(mapMenu, pending)) {
					pending = false;
				}
			}
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// ---- HUD compass ----
	//
	// hudmenu.swf (HUDMenu.as SetCompassMarkers): every frame the game fills CompassTargetDataA with 4 numbers per
	// compass marker [heading, alpha, frame, scale], and clip CompassMarkerList[i].movie shows entry i. The clips are
	// reused, so which marker clip i shows can change from frame to frame, and there's no ref in the data.
	//   - icon type colors: the frame gives the icon type (LocationMarkers / UndiscoveredMarkers + type)
	//   - ref colors: entries are matched to the colored refs by heading (direction from the player) and frame
	// Every clip is colored or put back to normal each frame.

	// A map marker the compass may show with the same icon as a colored ref: the colored refs themselves, and the
	// other markers with their icon types, so a clip of an uncolored marker isn't taken for a colored one.
	struct CompassTarget {
		double           heading;
		double           distance;
		double           frameDiscovered;
		double           frameUndiscovered;
		const IconColor* color;   // nullptr = the marker has no color of its own
	};

	constexpr double kHeadingTolerance = 3.0;   // degrees
	constexpr double kNearDistance = 150.0;     // game units
	constexpr int    kFramesBetweenTargetUpdates = 30;

	// How well a compass clip's heading matches a marker: 0 = exact, up to 1 = within the tolerance for its distance
	// (wider when closer), more than 1 = no match. Close up the heading can't be trusted: standing on a marker,
	// the game's heading for it can be anything. So a marker closer than kNearDistance always matches, scored
	// 1 to 1.5, so a clip only goes to it when no farther marker matches the clip.
	double HeadingScore(double diff, double distance) {
		if (distance < kNearDistance) {
			return 1.0 + diff / 360.0;
		}
		double tolerance = kHeadingTolerance + std::atan2(kNearDistance, distance) * 180.0 / std::numbers::pi;
		return diff <= tolerance ? diff / tolerance : 2.0;
	}

	// world is child or one of the worldspaces child is inside of. In a city worldspace (E.G WhiterunWorld)
	// the compass also shows the parent worldspace's (Tamriel's) markers, and the other way around.
	bool IsWorldOrParent(RE::TESWorldSpace* child, RE::TESWorldSpace* world) {
		for (int depth = 0; child && depth < 8; depth++) {
			if (child == world) {
				return true;
			}
			child = child->parentWorld;
		}
		return false;
	}

	// Can the compass show this map marker: it's in the player's current map markers (the markers for the current
	// worldspace or interior), or in the same / a parent / a child worldspace, or the same interior cell.
	bool CanBeOnCompass(RE::TESObjectREFR* ref, RE::TESWorldSpace* playerWorld, RE::TESObjectCELL* playerCell) {
		if (auto* playerMapMarkers = GetPlayerMapMarkers()) {
			RE::ObjectRefHandle handle = ref->GetHandle();
			for (auto& markerHandle : *playerMapMarkers) {
				if (markerHandle == handle) {
					return true;
				}
			}
		}
		if (playerWorld) {
			auto* refWorld = ref->GetWorldspace();
			return refWorld && (IsWorldOrParent(playerWorld, refWorld) || IsWorldOrParent(refWorld, playerWorld));
		}
		return ref->GetParentCell() == playerCell;
	}

	double HeadingTo(const RE::NiPoint3& from, const RE::NiPoint3& to) {
		double heading = std::atan2(to.x - from.x, to.y - from.y) * 180.0 / std::numbers::pi;   // 0 = north, clockwise
		return heading < 0 ? heading + 360.0 : heading;
	}

	double HeadingDifference(double a, double b) {
		double d = std::fabs(a - b);
		return d > 180.0 ? 360.0 - d : d;
	}

	bool GetNumberMember(RE::GFxValue& obj, const char* name, double& out) {
		RE::GFxValue v;
		if (!obj.GetMember(name, &v) || !v.IsNumber()) {
			return false;
		}
		out = v.GetNumber();
		return true;
	}

	// The icon type a compass frame shows, or -1 for quest / enemy / other markers.
	// The "LocationMarkers" / "UndiscoveredMarkers" label frames show icon type 1 (there's no frame for type 0),
	// so frame = label frame + type - 1.
	int GetCompassIconType(double frame, double locationsFrame, double undiscoveredFrame) {
		if (undiscoveredFrame > 0 && frame >= undiscoveredFrame) {
			return static_cast<int>(frame - undiscoveredFrame) + 1;
		}
		if (locationsFrame > 0 && frame >= locationsFrame) {
			return static_cast<int>(frame - locationsFrame) + 1;
		}
		return -1;
	}

	// The compass frames for an icon type, discovered and undiscovered.
	double GetCompassFrame(double labelFrame, double type) {
		return labelFrame + type - 1;
	}

	void ApplyCompassColors(RE::HUDMenu* hudMenu) {
		// the type strings only need turning into ints again when colors change
		static ColorsCopy wanted;
		static bool anyColoredLastFrame = false;
		static std::uint32_t lastRevision = 0;
		std::uint32_t revision = colorsRevision.load();
		if (revision != lastRevision) {
			lastRevision = revision;
			wanted = GetColors();
		}

		if (wanted.empty() && !anyColoredLastFrame) {
			return;
		}

		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || !hudMenu->uiMovie) {
			return;
		}

		// Debug log about every 3 seconds (set the log level to debug), to see where the compass matching stops.
		// static int logFrame = 0;
		// bool logThisFrame = false;
		// if (++logFrame >= 180) {
		// 	logFrame = 0;
		// 	logThisFrame = spdlog::default_logger()->should_log(spdlog::level::debug);
		// }

		// HUDMenu keeps "_level0.HUDMovieBaseInstance"; GetVariable is the fallback
		RE::GFxValue hud = hudMenu->GetRuntimeData().root;
		if (!hud.IsObject()) {
			hudMenu->uiMovie->GetVariable(&hud, "_level0.HUDMovieBaseInstance");
		}

		RE::GFxValue markerList, targetData;
		if (!hud.IsObject() ||
			!hud.GetMember("CompassMarkerList", &markerList) || !markerList.IsArray() ||
			!hud.GetMember("CompassTargetDataA", &targetData) || !targetData.IsArray()) {
			// if (logThisFrame) {
			// 	logger::debug("compass colors: HUDMovieBaseInstance [{}] CompassMarkerList [{}] CompassTargetDataA [{}] not found "
			// 		"(a HUD mod that replaces the vanilla compass?)", hud.IsObject(), markerList.IsArray(), targetData.IsArray());
			// }
			return;
		}

		double locationsFrame = 0, undiscoveredFrame = 0;
		GetNumberMember(hud, "CompassMarkerLocations", locationsFrame);
		GetNumberMember(hud, "CompassMarkerUndiscovered", undiscoveredFrame);

		// if (logThisFrame) {
		// 	logger::debug("compass colors: {} clips, {} data entries, LocationMarkers frame {}, UndiscoveredMarkers frame {}, "
		// 		"{} ref colors, {} type colors", markerList.GetArraySize(), targetData.GetArraySize() / 4, locationsFrame,
		// 		undiscoveredFrame, wanted.refs.size(), wanted.types.size());
		// 	for (std::uint32_t i = 0; i < markerList.GetArraySize() && i < 30; i++) {
		// 		RE::GFxValue h, f, e, c, ch, cf, cx, cname, ctarget, cdepth, applied;
		// 		targetData.GetElement(i * 4 + 0, &h);
		// 		targetData.GetElement(i * 4 + 2, &f);
		// 		if (markerList.GetElement(i, &e) && e.IsObject()) {
		// 			e.GetMember("heading", &ch);
		// 			if (e.GetMember("movie", &c) && c.IsDisplayObject()) {
		// 				c.GetMember("_currentframe", &cf);
		// 				c.GetMember("_x", &cx);
		// 				c.GetMember("_name", &cname);
		// 				c.GetMember("_target", &ctarget);
		// 				c.Invoke("getDepth", &cdepth);
		// 				c.GetMember(kAppliedMember, &applied);
		// 			}
		// 		}
		// 		auto num = [](const RE::GFxValue& v) { return v.IsNumber() ? v.GetNumber() : -1.0; };
		// 		auto str = [](const RE::GFxValue& v) { return v.IsString() ? std::string(v.GetString()) : std::string("?"); };
		// 		logger::debug("    entry {}: data heading {} frame {} | clip heading {} frame {} -> icon type {} x {} | name {} target {} depth {} color {}", i,
		// 			num(h), num(f), num(ch), num(cf), GetCompassIconType(num(cf), locationsFrame, undiscoveredFrame), num(cx),
		// 			str(cname), str(ctarget), num(cdepth), num(applied));
		// 	}
		// }

		auto playerPos = player->GetPosition();
		auto* playerWorld = player->GetWorldspace();
		auto* playerCell = player->GetParentCell();

		// The markers to match by heading, found again every few frames and when colors change:
		// the colored refs the compass can show, and the current map markers with the same icon types.
		static std::vector<RE::ObjectRefHandle> targetHandles;
		static int targetFrame = 0;
		static std::uint32_t targetRevision = 0;
		if (wanted.refs.empty()) {
			targetHandles.clear();
		}
		else if (targetRevision != revision || ++targetFrame >= kFramesBetweenTargetUpdates) {
			targetRevision = revision;
			targetFrame = 0;
			targetHandles.clear();

			std::unordered_set<int> coloredTypes;
			for (auto& [id, color] : wanted.refs) {
				auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
				if (!ref || ref->IsDisabled()) {
					continue;
				}
				auto* extra = ref->extraList.GetByType<RE::ExtraMapMarker>();
				if (!extra || !extra->mapData || !CanBeOnCompass(ref, playerWorld, playerCell)) {
					continue;
				}
				coloredTypes.insert(static_cast<int>(extra->mapData->type.underlying()));
				targetHandles.push_back(ref->GetHandle());
			}

			if (auto* playerMapMarkers = GetPlayerMapMarkers(); playerMapMarkers && !coloredTypes.empty()) {
				for (auto& markerHandle : *playerMapMarkers) {
					auto ref = markerHandle.get();
					if (!ref || wanted.refs.contains(ref->GetFormID())) {
						continue;   // colored refs are in the list already
					}
					auto* extra = ref->extraList.GetByType<RE::ExtraMapMarker>();
					if (extra && extra->mapData && coloredTypes.contains(static_cast<int>(extra->mapData->type.underlying()))) {
						targetHandles.push_back(markerHandle);
					}
				}
			}
		}

		// their heading and distance from the player this frame
		std::vector<CompassTarget> targets;
		targets.reserve(targetHandles.size());
		for (auto& handle : targetHandles) {
			auto ref = handle.get();
			if (!ref || ref->IsDisabled()) {
				continue;
			}
			auto* extra = ref->extraList.GetByType<RE::ExtraMapMarker>();
			if (!extra || !extra->mapData) {
				continue;
			}
			const IconColor* color = nullptr;
			if (auto it = wanted.refs.find(ref->GetFormID()); it != wanted.refs.end()) {
				color = &it->second;
			}
			auto refPos = ref->GetPosition();
			double type = static_cast<double>(extra->mapData->type.underlying());
			targets.push_back({ HeadingTo(playerPos, refPos), static_cast<double>(playerPos.GetDistance(refPos)),
				GetCompassFrame(locationsFrame, type), GetCompassFrame(undiscoveredFrame, type), color });
		}

		// for the debug log: per colored target, whether a clip matched it, and the closest heading of a clip with its frame
		std::vector<bool>   targetMatched(targets.size(), false);
		std::vector<double> targetClosest(targets.size(), -1.0);

		bool anyColored = false;
		std::uint32_t count = markerList.GetArraySize();
		for (std::uint32_t i = 0; i < count; i++) {
			RE::GFxValue entry, clip;
			if (!markerList.GetElement(i, &entry) || !entry.IsObject() || !entry.GetMember("movie", &clip) || !clip.IsDisplayObject()) {
				continue;
			}

			// The heading and frame come from the clip's own list entry and the clip itself, not from CompassTargetDataA:
			// the data array can already hold the next frame's markers, so data[i] isn't always what clip i shows.
			const IconColor* color = nullptr;
			RE::GFxValue heading, frame;
			if (!wanted.empty() && entry.GetMember("heading", &heading) && clip.GetMember("_currentframe", &frame) &&
				heading.IsNumber() && frame.IsNumber()) {
				// The marker this clip shows: the one with the same icon frame and the best heading score (see HeadingScore).
				// Then its own color, if it has one.
				double bestScore = 1.5;
				std::int64_t bestTarget = -1;
				for (std::size_t t = 0; t < targets.size(); t++) {
					auto& target = targets[t];
					if (frame.GetNumber() != target.frameDiscovered && frame.GetNumber() != target.frameUndiscovered) {
						continue;
					}
					double diff = HeadingDifference(heading.GetNumber(), target.heading);
					if (targetClosest[t] < 0 || diff < HeadingDifference(targetClosest[t], target.heading)) {
						targetClosest[t] = heading.GetNumber();
					}
					double score = HeadingScore(diff, target.distance);
					if (score <= bestScore) {
						bestScore = score;
						bestTarget = static_cast<std::int64_t>(t);
					}
				}
				if (bestTarget >= 0) {
					targetMatched[bestTarget] = true;
					color = targets[bestTarget].color;   // nullptr for a marker without its own color
				}
				
				// then the icon type's color, then the default. Quest / enemy / door entries have no icon type (-1).
				if (!color) {
					int type = GetCompassIconType(frame.GetNumber(), locationsFrame, undiscoveredFrame);
					if (type >= 0) {
						if (auto it = wanted.types.find(type); it != wanted.types.end()) {
							color = &it->second;
						}
						else if (wanted.fallback) {
							color = &*wanted.fallback;
						}
					}
				}
			}

			RE::GFxValue applied;
			bool hasApplied = clip.GetMember(kAppliedMember, &applied) && applied.IsNumber();
			if (color) {
				anyColored = true;
				if (!hasApplied || applied.GetNumber() != color->Value()) {
					SetClipColor(hudMenu->uiMovie.get(), clip, color);
				}
			}
			else if (hasApplied) {
				SetClipColor(hudMenu->uiMovie.get(), clip, nullptr);   // this clip now shows a marker without a color
			}
		}
		anyColoredLastFrame = anyColored;

		// Debug log about every 3 seconds (set the log level to debug): ref colors that no compass clip matched.
		// closest clip heading -1 = no clip on the compass shows that marker's icon frame.
		// static int unmatchedLogFrame = 0;
		// if (!targets.empty() && ++unmatchedLogFrame >= 180) {
		// 	unmatchedLogFrame = 0;
		// 	if (spdlog::default_logger()->should_log(spdlog::level::debug)) {
		// 		for (std::size_t t = 0; t < targets.size(); t++) {
		// 			if (targets[t].color && !targetMatched[t]) {
		// 				logger::debug("compass colors: ref color not matched: heading {:.2f} distance {:.0f} frames {} / {}, closest clip heading with that frame {:.2f}",
		// 					targets[t].heading, targets[t].distance, targets[t].frameDiscovered, targets[t].frameUndiscovered, targetClosest[t]);
		// 			}
		// 		}
		// 	}
		// }
	}

	struct HUDAdvanceMovieHook {
		static void thunk(RE::HUDMenu* a_hud, float a_interval, std::uint32_t a_currentTime) {
			func(a_hud, a_interval, a_currentTime);
			ApplyCompassColors(a_hud);   // every frame: the compass reassigns its clips every frame
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	// Call once, at kDataLoaded or earlier. write_vfunc only changes a vtable entry, so no trampoline is needed.
	void Install() {
		REL::Relocation<std::uintptr_t> mapVtbl{ RE::VTABLE_MapMenu[0] };
		AdvanceMovieHook::func = mapVtbl.write_vfunc(0x5, AdvanceMovieHook::thunk);   // IMenu::AdvanceMovie

		REL::Relocation<std::uintptr_t> hudVtbl{ RE::VTABLE_HUDMenu[0] };
		HUDAdvanceMovieHook::func = hudVtbl.write_vfunc(0x5, HUDAdvanceMovieHook::thunk);

		logger::info("map marker color hooks installed");
	}
}

// ---- Papyrus ----

// Sets the default color that all map markers use. color: 0xRRGGBB, or -1 to clear.
void SetMapMarkerDefaultColor(RE::StaticFunctionTag*, int color, int mode) {
	MapMarkerColors::colorsMutex.lock();
	if (color < 0) {
		MapMarkerColors::defaultColor.reset();
	}
	else {
		MapMarkerColors::defaultColor = MapMarkerColors::IconColor{ static_cast<std::uint32_t>(color) & 0xFFFFFF, mode == 1 ? 1 : 0 };
	}
	MapMarkerColors::colorsMutex.unlock();
	MapMarkerColors::colorsRevision++;
}

// Gets the default color that all map markers use. Returns -1 if not set.
int GetMapMarkerDefaultColor(RE::StaticFunctionTag*) {
	int result = -1;
	MapMarkerColors::colorsMutex.lock();
	if (MapMarkerColors::defaultColor) {
		result = static_cast<int>(MapMarkerColors::defaultColor->rgb);
	}
	MapMarkerColors::colorsMutex.unlock();
	return result;
}

// iconType: icon type string, E.G "kCity" or an MMF icon name. color: 0xRRGGBB, or -1 to remove the color.
// The string is turned into an icon type when colors are applied, so MMF icons can be set before the HUD has loaded.
bool SetMapMarkerIconTypeColor(RE::StaticFunctionTag*, std::string iconType, int color, int mode) {
	if (iconType.empty()) {
		return false;
	}
	std::string key = iconType;
	gfuncs::ConvertToLowerCase(key);

	MapMarkerColors::colorsMutex.lock();
	if (color < 0) {
		MapMarkerColors::typeColors.erase(key);
	}
	else {
		MapMarkerColors::typeColors[key] = { iconType, { static_cast<std::uint32_t>(color) & 0xFFFFFF, mode == 1 ? 1 : 0 } };
	}
	MapMarkerColors::colorsMutex.unlock();

	MapMarkerColors::colorsRevision++;
	//set all loaded map marker colors ?
	return true;
}

int GetMapMarkerIconTypeColor(RE::StaticFunctionTag*, std::string iconType, bool upwardsColor) {
	gfuncs::ConvertToLowerCase(iconType);
	int result = -1;
	MapMarkerColors::colorsMutex.lock();
	auto it = MapMarkerColors::typeColors.find(iconType);
	if (it != MapMarkerColors::typeColors.end()) {
		result = static_cast<int>(it->second.color.rgb);
	}
	MapMarkerColors::colorsMutex.unlock();
	
	if (result == -1 && upwardsColor){
		result = GetMapMarkerDefaultColor(nullptr);
	}
	return result;
}

std::vector<int> GetMapMarkerIconTypeColors(RE::StaticFunctionTag*, std::vector<std::string> iconTypes, bool upwardsColor) {
	std::uint32_t size = iconTypes.size();
	std::vector<int> results = std::vector<int>(size);
	
	if (upwardsColor){
		int defaultColor = GetMapMarkerDefaultColor(nullptr);
		
		MapMarkerColors::colorsMutex.lock();
		
		for (std::uint32_t i = 0; i < size; i++){
			std::string iconType = iconTypes[i];
			gfuncs::ConvertToLowerCase(iconType);
			int result = -1;
			auto it = MapMarkerColors::typeColors.find(iconType);
			if (it != MapMarkerColors::typeColors.end()) {
				result = static_cast<int>(it->second.color.rgb);
			}
			
			if (result == -1){
				result = defaultColor;
			}
			results[i] = result;
		}
	}
	else {
		MapMarkerColors::colorsMutex.lock();
		
		for (std::uint32_t i = 0; i < size; i++){
			std::string iconType = iconTypes[i];
			gfuncs::ConvertToLowerCase(iconType);
			int result = -1;
			auto it = MapMarkerColors::typeColors.find(iconType);
			if (it != MapMarkerColors::typeColors.end()) {
				result = static_cast<int>(it->second.color.rgb);
				results[i] = result;
			}
		}
	}
	
	MapMarkerColors::colorsMutex.unlock();
	return results;
}

// Removes all icon type colors. Colors set for map marker refs stay.
void ClearMapMarkerIconTypeColors(RE::StaticFunctionTag*) {
	MapMarkerColors::colorsMutex.lock();
	MapMarkerColors::typeColors.clear();
	MapMarkerColors::colorsMutex.unlock();
	MapMarkerColors::colorsRevision++;
}

// color: 0xRRGGBB, or -1 to remove the color. mode: 0 = tint (keeps the icon's shading), 1 = solid color.
bool SetMapMarkerIconColor(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, int color, int mode) {
	if (!IsMapMarker(nullptr, mapMarker)) {
		logger::warn("SetMapMarkerIconColor: mapMarker isn't a map marker");
		return false;
	}

	RE::FormID id = mapMarker->GetFormID();
	MapMarkerColors::colorsMutex.lock();
	if (color < 0) {
		MapMarkerColors::colors.erase(id);
	}
	else {
		MapMarkerColors::colors[id] = { static_cast<std::uint32_t>(color) & 0xFFFFFF, mode == 1 ? 1 : 0 };
	}
	MapMarkerColors::colorsMutex.unlock();

	MapMarkerColors::colorsRevision++;   // applied on the next frame
	return true;
}

int GetMapMarkerIconColor(RE::StaticFunctionTag*, RE::TESObjectREFR* mapMarker, bool upwardsColor) {
	if (!gfuncs::IsFormValid(mapMarker)) {
		return -1;
	}
	
	int result = -1;
	MapMarkerColors::colorsMutex.lock();
	auto it = MapMarkerColors::colors.find(mapMarker->GetFormID());
	if (it != MapMarkerColors::colors.end()) {
		result = static_cast<int>(it->second.rgb);
	}
	MapMarkerColors::colorsMutex.unlock();
	
	if (result == -1 && upwardsColor){
		std::string iconType = GetMapMarkerIconTypeString(nullptr, mapMarker);
		result = GetMapMarkerIconTypeColor(nullptr, iconType, true);
	}
	return result;
}

std::vector<int> GetMapMarkerIconColors(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers, bool upwardsColor) {
	std::uint32_t size = mapMarkers.size();
	std::vector<int> results = std::vector<int>(size);
	
	if (upwardsColor){
		int defaultColor = GetMapMarkerDefaultColor(nullptr);
		MapMarkerColors::colorsMutex.lock();
		
		for (std::uint32_t i = 0; i < size; i++){
			int result = -1;
			RE::TESObjectREFR* mapMarker = mapMarkers[i];
			if (!gfuncs::IsFormValid(mapMarker)) {
				results[i] = result;
				continue;
			}
			
			auto it = MapMarkerColors::colors.find(mapMarker->GetFormID());
			if (it != MapMarkerColors::colors.end()) {
				result = static_cast<int>(it->second.rgb);
			}
			
			if (result == -1){
				std::string iconType = GetMapMarkerIconTypeStringCpp(mapMarker, false);
				
				//GetMapMarkerIconTypeColor
				gfuncs::ConvertToLowerCase(iconType);
				auto it = MapMarkerColors::typeColors.find(iconType);
				if (it != MapMarkerColors::typeColors.end()) {
					result = static_cast<int>(it->second.color.rgb);
				}
			}
			
			if (result == -1){
				result = defaultColor;
			}
			results[i] = result;
		}
	}
	else {
		MapMarkerColors::colorsMutex.lock();
		
		for (std::uint32_t i = 0; i < size; i++){
			int result = -1;
			RE::TESObjectREFR* mapMarker = mapMarkers[i];
			if (!gfuncs::IsFormValid(mapMarker)) {
				results[i] = result;
				continue;
			}
			
			auto it = MapMarkerColors::colors.find(mapMarker->GetFormID());
			if (it != MapMarkerColors::colors.end()) {
				result = static_cast<int>(it->second.rgb);
			}
			
			results[i] = result;
		}
	}
	
	MapMarkerColors::colorsMutex.unlock();
	
	return results;
}

// Removes the colors set for map marker refs. Icon type colors stay.
void ClearMapMarkerIconColors(RE::StaticFunctionTag*) {
	MapMarkerColors::colorsMutex.lock();
	MapMarkerColors::colors.clear();
	MapMarkerColors::colorsMutex.unlock();
	MapMarkerColors::colorsRevision++;
}


// ================================================================================================================================================

void LogMapMarkerRefs(RE::StaticFunctionTag*, std::vector<RE::TESObjectREFR*> mapMarkers){ 
	std::uint32_t i = 0; 
	
	for (auto* marker : mapMarkers){
		if (!gfuncs::IsFormValid(marker)){
			logger::info("[{}]: marker is none", i);
			continue;
		}
		
		std::string name = GetMapMarkerName(nullptr, marker);
		std::string sIcon = GetMapMarkerIconTypeString(nullptr, marker);
		RE::TESForm* origin = GetCellOrWorldSpaceOriginForRef(nullptr, marker);
		std::string sOrigin = gfuncs::GetFormDataString(origin);
		RE::FormID id = marker->GetFormID(); 
		
		logger::info("[{}]: name[{}] icon[{}] formId[{:08X}] origin form: --{}--", 
			i, name, sIcon, id, sOrigin
		);
		i++;
	}
}

// The art for each icon type, for LoadListIcons: "<swf>|<symbol>" or "<swf>|<symbol>|<frame>".
//   - MMF icons, and vanilla icons an MMF config gives new art: the config's source .swf and exported symbol
//   - other vanilla icons: SkyUI's map icon art, "skyui/mapmarkerart.swf|MapMarkerArt|<type + 1>"
//   - types below 0, and MMF types with no source found: ""
std::string GetMapMarkerIconPath(RE::StaticFunctionTag*, int iconType) {
	auto icons = mmf::GetIconTable();   // empty without MMF
	if (iconType < 0) {
		return "";
	}
	
	auto it = icons.sourceByType.find(iconType);
	if (it != icons.sourceByType.end() && !it->second.path.empty() && !it->second.exportName.empty()) {
		return (it->second.path + "|" + it->second.exportName);
	}
	else if (iconType < mmf::kFirstPossibleCustomIcon) {
		return ("skyui/mapmarkerart.swf|MapMarkerArt|" + std::to_string(iconType + 1));
	}
	else {
		logger::debug("GetMapMarkerIconPaths: no art found for icon iconType {}", iconType);
		return "";
	}
	return "";
}

// The art for each icon type, for LoadListIcons: "<swf>|<symbol>" or "<swf>|<symbol>|<frame>".
//   - MMF icons, and vanilla icons an MMF config gives new art: the config's source .swf and exported symbol
//   - other vanilla icons: SkyUI's map icon art, "skyui/mapmarkerart.swf|MapMarkerArt|<type + 1>"
//   - types below 0, and MMF types with no source found: ""
std::vector<std::string> GetMapMarkerIconPaths(RE::StaticFunctionTag*, std::vector<int> iconTypes) {
	auto icons = mmf::GetIconTable();   // empty without MMF
	std::vector<std::string> paths;
	paths.reserve(iconTypes.size());
	for (int type : iconTypes) {
		if (type < 0) {
			paths.push_back("");
			continue;
		}
		auto it = icons.sourceByType.find(type);
		if (it != icons.sourceByType.end() && !it->second.path.empty() && !it->second.exportName.empty()) {
			paths.push_back(it->second.path + "|" + it->second.exportName);
		}
		else if (type < mmf::kFirstPossibleCustomIcon) {
			paths.push_back("skyui/mapmarkerart.swf|MapMarkerArt|" + std::to_string(type + 1));
		}
		else {
			logger::debug("GetMapMarkerIconPaths: no art found for icon type {}", type);
			paths.push_back("");
		}
	}
	return paths;
}


namespace MapMarker {
	void RegisterMapMarkerFrameworkListener() { //called from kPostLoad in plugin.cpp 
		if (SKSE::GetMessagingInterface()->RegisterListener("MapMarkerFramework", mmf::OnMessage)) {
			logger::info("listening for MapMarkerFramework");
		}
	}
	
	bool BindPapyrusFunctions(RE::BSScript::IVirtualMachine* vm) {
    	vm->RegisterFunction("IsMapMarker", "DbSkseFunctions", IsMapMarker);
    	vm->RegisterFunction("IsRefVisibleOnLocalMap", "DbSkseFunctions", IsRefVisibleOnLocalMap);
    	vm->RegisterFunction("GetRefsVisibleOnTheLocalMap", "DbSkseFunctions", GetRefsVisibleOnTheLocalMap);
		vm->RegisterFunction("GetHighlightedMapMarker", "DbSkseFunctions", GetHighlightedMapMarker);
		vm->RegisterFunction("CreateMapMarker", "DbSkseFunctions", CreateMapMarker);
		vm->RegisterFunction("DestroyMapMarker", "DbSkseFunctions", DestroyMapMarker);
		vm->RegisterFunction("SetMapMarkerName", "DbSkseFunctions", SetMapMarkerName);
		vm->RegisterFunction("GetMapMarkerName", "DbSkseFunctions", GetMapMarkerName);
		vm->RegisterFunction("SetMapMarkerIconType", "DbSkseFunctions", SetMapMarkerIconType);
		vm->RegisterFunction("SetMapMarkerIconTypeString", "DbSkseFunctions", SetMapMarkerIconTypeString);
		vm->RegisterFunction("GetMapMarkerIconType", "DbSkseFunctions", GetMapMarkerIconType);
		vm->RegisterFunction("GetMapMarkerIconTypeString", "DbSkseFunctions", GetMapMarkerIconTypeString);
		vm->RegisterFunction("GetMapMarkerIconTypeStrings", "DbSkseFunctions", GetMapMarkerIconTypeStrings);
		vm->RegisterFunction("GetMapMarkerIconTypeStringInt", "DbSkseFunctions", GetMapMarkerIconTypeStringInt);
		vm->RegisterFunction("GetMapMarkerIconTypeStringInts", "DbSkseFunctions", GetMapMarkerIconTypeStringInts);
		vm->RegisterFunction("GetMapMarkerIconTypeInt", "DbSkseFunctions", GetMapMarkerIconTypeInt);
		vm->RegisterFunction("GetMapMarkerIconTypeInts", "DbSkseFunctions", GetMapMarkerIconTypeInts);
		vm->RegisterFunction("SetMapMarkerVisible", "DbSkseFunctions", SetMapMarkerVisible);
		vm->RegisterFunction("SetCanFastTravelToMarker", "DbSkseFunctions", SetCanFastTravelToMarker);
		vm->RegisterFunction("GetMapMarkerVisibilityStatus", "DbSkseFunctions", GetMapMarkerVisibilityStatus);
		vm->RegisterFunction("GetMapMarkerVisibilityStatuses", "DbSkseFunctions", GetMapMarkerVisibilityStatuses);
		vm->RegisterFunction("GetAllMapMarkerRefs", "DbSkseFunctions", GetAllMapMarkerRefs);
		vm->RegisterFunction("GetCurrentMapMarkerRefs", "DbSkseFunctions", GetCurrentMapMarkerRefs);
		vm->RegisterFunction("GetCellOrWorldSpaceOriginForRef", "DbSkseFunctions", GetCellOrWorldSpaceOriginForRef);
		vm->RegisterFunction("GetCellOrWorldSpaceOriginForRefs", "DbSkseFunctions", GetCellOrWorldSpaceOriginForRefs);
		vm->RegisterFunction("SetCellOrWorldSpaceOriginForRef", "DbSkseFunctions", SetCellOrWorldSpaceOriginForRef);
		vm->RegisterFunction("SortMapMarkers", "DbSkseFunctions", SortMapMarkers);
		vm->RegisterFunction("FilterMapMarkersByIconType", "DbSkseFunctions", FilterMapMarkersByIconType);
		vm->RegisterFunction("FilterMapMarkersByOrigin", "DbSkseFunctions", FilterMapMarkersByOrigin);
		vm->RegisterFunction("GetMapMarkerNames", "DbSkseFunctions", GetMapMarkerNames);
		vm->RegisterFunction("GetMapMarkerIconTypes", "DbSkseFunctions", GetMapMarkerIconTypes);
		vm->RegisterFunction("LogMapMarkerRefs", "DbSkseFunctions", LogMapMarkerRefs);
		
		vm->RegisterFunction("IsMapMarkerFrameworkInstalled", "DbSkseFunctions", IsMapMarkerFrameworkInstalled);
		vm->RegisterFunction("GetNumOfMapMarkerFrameworkIcons", "DbSkseFunctions", GetNumOfMapMarkerFrameworkIcons);
		vm->RegisterFunction("GetMapMarkerFrameworkIconTypeName", "DbSkseFunctions", GetMapMarkerFrameworkIconTypeName);
		vm->RegisterFunction("GetMapMarkerFrameworkIconTypeNames", "DbSkseFunctions", GetMapMarkerFrameworkIconTypeNames);
		vm->RegisterFunction("GetMapMarkerFrameworkIconType", "DbSkseFunctions", GetMapMarkerFrameworkIconType);
		vm->RegisterFunction("GetMapMarkerFrameworkIconTypes", "DbSkseFunctions", GetMapMarkerFrameworkIconTypes);
		vm->RegisterFunction("SetMapMarkerFrameworkIconType", "DbSkseFunctions", SetMapMarkerFrameworkIconType);
		vm->RegisterFunction("GetAllMapMarkerFrameworkRefs", "DbSkseFunctions", GetAllMapMarkerFrameworkRefs);
		
		vm->RegisterFunction("SetMapMarkerDefaultColor", "DbSkseFunctions", SetMapMarkerDefaultColor);              
		vm->RegisterFunction("GetMapMarkerDefaultColor", "DbSkseFunctions", GetMapMarkerDefaultColor);              
		vm->RegisterFunction("SetMapMarkerIconColor", "DbSkseFunctions", SetMapMarkerIconColor);              
		vm->RegisterFunction("GetMapMarkerIconColor", "DbSkseFunctions", GetMapMarkerIconColor);              
		vm->RegisterFunction("GetMapMarkerIconColors", "DbSkseFunctions", GetMapMarkerIconColors);              
		vm->RegisterFunction("ClearMapMarkerIconColors", "DbSkseFunctions", ClearMapMarkerIconColors);        
		vm->RegisterFunction("SetMapMarkerIconTypeColor", "DbSkseFunctions", SetMapMarkerIconTypeColor);      
		vm->RegisterFunction("GetMapMarkerIconTypeColor", "DbSkseFunctions", GetMapMarkerIconTypeColor);      
		vm->RegisterFunction("GetMapMarkerIconTypeColors", "DbSkseFunctions", GetMapMarkerIconTypeColors);      
		vm->RegisterFunction("ClearMapMarkerIconTypeColors", "DbSkseFunctions", ClearMapMarkerIconTypeColors);
		vm->RegisterFunction("GetMapMarkerIconPath", "DbSkseFunctions", GetMapMarkerIconPath);
		vm->RegisterFunction("GetMapMarkerIconPaths", "DbSkseFunctions", GetMapMarkerIconPaths);
		
        return true;
    }
} 
