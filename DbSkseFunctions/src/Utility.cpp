#include <Windows.h>
#include <cctype>
#include <format>
#include <mutex>
#include <string.h>
#include <string>
#include <unordered_map>
#include <detours.h>
#include <vector>
#include "Utility.h"
#include "GeneralFunctions.h"
#include "RE/B/BGSBaseAlias.h"
#include "RE/B/BSCoreTypes.h"
#include "RE/T/TESObjectREFR.h"
#include "RE/T/TypeTraits.h"
#include "SKSE/Logger.h"
#include "Serialization.h"
#include "editorID.hpp"
#include "SharedVariables.h"
#include "STLThunk.h"

enum logLevel { trace, debug, info, warn, error, critical };
enum debugLevel { notification, messageBox };

std::vector<std::string> magicDescriptionTags = { "<mag>", "<dur>", "<area>" };

//forward dec
std::string GetDescription(RE::TESForm* akForm, std::string newLineReplacer);

float GetGameHoursPassed(RE::StaticFunctionTag*) {
	auto* calendar = RE::Calendar::GetSingleton();
    if (!calendar) {
        logger::error("calendar not found");
        return 0.0;
    }
    return calendar->GetHoursPassed();
}

float GameHoursToRealTimeSeconds(RE::StaticFunctionTag*, float gameHours) {
	auto* calendar = RE::Calendar::GetSingleton();
    if (!calendar) {
        logger::error("calendar not found");
        return 0.0;
    }
    float timeScale = calendar->GetTimescale(); //timeScale is minutes ratio
    float gameMinutes = gameHours * 60.0;
    float realMinutes = gameMinutes / timeScale;
    return (realMinutes * 60.0);
}

bool IsGamePaused(RE::StaticFunctionTag*) {
	auto* ui = RE::UI::GetSingleton();
    if (!ui) {
        logger::error("ui not found");
        return false;
    }
    return ui->GameIsPaused();
}

bool IsInMenu(RE::StaticFunctionTag*) {
    //std::lock_guard<std::recursive_mutex> lock(openedMenusMutex); 

	auto* ui = RE::UI::GetSingleton();
    if (ui) {
        //hud menu is always open, unless closed by another mod.
        if (ui->IsMenuOpen(RE::HUDMenu::MENU_NAME)) {
            return (ui->menuStack.size() > 1);
        }
        else {
            return (ui->menuStack.size() > 0);
        }
    }

    return false;
}

bool IsLocalMapMenuOpen(RE::StaticFunctionTag*) {
	auto* ui = RE::UI::GetSingleton();
    if (!ui) {
        return false;
    }
	
	if (!ui->IsMenuOpen(RE::MapMenu::MENU_NAME) ){
		return false;
	}
	
    RE::GPtr<RE::MapMenu> menu = ui->GetMenu<RE::MapMenu>();
    if (!menu) {
        return false;
    }
	
	RE::LocalMapMenu* localMapMenu = nullptr;
	
	if (REL::Module::IsVR()) {
		auto* data = menu->GetVRRuntimeData();
		if (data){
			localMapMenu = &data->localMapMenu; 
		}
	} 
	else { 
		auto* data = menu->GetRuntimeData();
		if (data){
			localMapMenu = &data->localMapMenu; 
		}
	}
	
	if (!localMapMenu){
		return false;
	}
	
	auto* runtimeData = &localMapMenu->GetRuntimeData();
	if (!runtimeData){
		return false;
	}
	
	// logger::trace("showingMap[{}]", runtimeData->showingMap);
	
	return runtimeData->showingMap;
}

std::string GetLastMenuOpened(RE::StaticFunctionTag*) {
    return sv::lastMenuOpened;
}

// Names of all open menus, in stack order: the first is at the bottom, the last is the one on top.
std::vector<std::string> GetAllMenusOpened(RE::StaticFunctionTag*) {
	std::vector<std::string> v;

	auto* ui = RE::UI::GetSingleton();
	if (!ui) {
		return v;
	}

	for (auto& menu : ui->menuStack) {
		if (!menu) {
			continue;
		}
		for (auto& entry : ui->menuMap) {
			if (entry.second.menu && entry.second.menu.get() == menu.get()) {
				std::string name = gfuncs::SafeString(entry.first.c_str());
				if (name.empty()){
					continue;
				}
				v.push_back(name);
				break;
			}
		}
	}
	return v;
}

void RefreshItemMenu(RE::StaticFunctionTag*) {
    gfuncs::RefreshItemMenu();
}

void RefreshMapMenu(RE::StaticFunctionTag*) {
	gfuncs::RefreshMapMenu();
}

RE::TESForm* GetLoadMenuLocation() {
	auto* ui = RE::UI::GetSingleton();
    if (!ui) {
        logger::error("couldn't find ui");
        return nullptr;
    }

    auto loadingMenuGPtr = ui->GetMenu(RE::LoadingMenu::MENU_NAME);
    if (!loadingMenuGPtr) {
        logger::error("couldn't find loadingMenu");
        return nullptr;
    }

    auto* uiMenu = loadingMenuGPtr.get();
    if (!uiMenu) {
        logger::error("couldn't find uiMenu from loadingMenuGPtr");
        return nullptr;
    }

    RE::LoadingMenu* loadingMenu = static_cast<RE::LoadingMenu*>(uiMenu);
    if (!loadingMenu) {
        logger::error("couldn't find loadingMenu from uiMenu");
        return nullptr;
    }

    auto data = loadingMenu->GetRuntimeData();
    if (gfuncs::IsFormValid(data.currentLocation)) {
        return data.currentLocation;
    }
    else {
        return nullptr;
    }
}

bool LoadMostRecentSaveGame(RE::StaticFunctionTag*) {
    //auto manager = RE::UISaveLoadManager::ProcessEvent();
    auto* manager = RE::BGSSaveLoadManager::GetSingleton();
    if (!manager) {
        logger::error("BGSSaveLoadManager not found");
        return false;
    }

    logger::trace("loading most recent save");

    return manager->LoadMostRecentSaveGame();
}

std::vector<std::string> GetFormDescriptionsAsStrings(std::vector<RE::TESForm*> akForms, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer, int noneStringType, std::string nullFormString) {
    std::vector<std::string> descriptions;

    if (noneStringType == 2 && maxCharacters > 0) {
        for (auto* akForm : akForms) {
            if (!gfuncs::IsFormValid(akForm)) {
                descriptions.push_back(nullFormString);
                continue;
            }
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = gfuncs::IntToHex(akForm->GetFormID());
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            descriptions.push_back(description);
        }
    }
    else if (noneStringType == 1 && maxCharacters > 0) {
        for (auto* akForm : akForms) {
            if (!gfuncs::IsFormValid(akForm)) {
                descriptions.push_back(nullFormString);
                continue;
            }
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = GetFormEditorId(nullptr, akForm, "");
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            descriptions.push_back(description);
        }
    }
    else if (noneStringType == 2) {
        for (auto* akForm : akForms) {
            if (!gfuncs::IsFormValid(akForm)) {
                descriptions.push_back(nullFormString);
                continue;
            }
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = gfuncs::IntToHex(akForm->GetFormID());
            }
            descriptions.push_back(description);
        }
    }
    else if (noneStringType == 1) {
        for (auto* akForm : akForms) {
            if (!gfuncs::IsFormValid(akForm)) {
                descriptions.push_back(nullFormString);
                continue;
            }
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = GetFormEditorId(nullptr, akForm, "");
            }
            descriptions.push_back(description);
        }
    }
    else if (maxCharacters > 0) {
        for (auto* akForm : akForms) {
            if (!gfuncs::IsFormValid(akForm)) {
                descriptions.push_back(nullFormString);
                continue;
            }
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            descriptions.push_back(description);
        }
    }
    else {
        for (auto* akForm : akForms) {
            if (!gfuncs::IsFormValid(akForm)) {
                descriptions.push_back(nullFormString);
                continue;
            }
            std::string description = GetDescription(akForm, newLineReplacer);
            descriptions.push_back(description);
        }
    }

    if (sortOption == 1 || sortOption == 2) {
        std::sort(descriptions.begin(), descriptions.end());
        if (sortOption == 2) {
            std::reverse(descriptions.begin(), descriptions.end());
        }
    }
    return descriptions;
}

std::vector<std::string> GetFormDescriptionsAsStrings(RE::BGSListForm* akFormlist, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer, int noneStringType, std::string nullFormString) {
    std::vector<std::string> descriptions;

    int m = akFormlist->forms.size();

    if (noneStringType == 2 && maxCharacters > 0) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            if (!gfuncs::IsFormValid(form)) {
                descriptions.push_back(nullFormString);
                return RE::BSContainer::ForEachResult::kContinue;
            }
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = gfuncs::IntToHex(form->GetFormID());
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (noneStringType == 1 && maxCharacters > 0) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            if (!gfuncs::IsFormValid(form)) {
                descriptions.push_back(nullFormString);
                return RE::BSContainer::ForEachResult::kContinue;
            }
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = GetFormEditorId(nullptr, form, "");
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            descriptions.push_back(description);

            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (noneStringType == 2) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            if (!gfuncs::IsFormValid(form)) {
                descriptions.push_back(nullFormString);
                return RE::BSContainer::ForEachResult::kContinue;
            }
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = gfuncs::IntToHex(form->GetFormID());
            }
            descriptions.push_back(description);

            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (noneStringType == 1) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            if (!gfuncs::IsFormValid(form)) {
                descriptions.push_back(nullFormString);
                return RE::BSContainer::ForEachResult::kContinue;
            }
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = GetFormEditorId(nullptr, form, "");
            }
            descriptions.push_back(description);

            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (maxCharacters > 0) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            if (!gfuncs::IsFormValid(form)) {
                descriptions.push_back(nullFormString);
                return RE::BSContainer::ForEachResult::kContinue;
            }
            std::string description = GetDescription(form, newLineReplacer);
            if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            descriptions.push_back(description);

            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            if (!gfuncs::IsFormValid(form)) {
                descriptions.push_back(nullFormString);
                return RE::BSContainer::ForEachResult::kContinue;
            }
            std::string description = GetDescription(form, newLineReplacer);
            descriptions.push_back(description);

            return RE::BSContainer::ForEachResult::kContinue;
            });
    }

    if (sortOption == 1 || sortOption == 2) {
        std::sort(descriptions.begin(), descriptions.end());
        if (sortOption == 2) {
            std::reverse(descriptions.begin(), descriptions.end());
        }
    }
    return descriptions;
}

std::vector<std::string> getFormNamesAndDescriptionsAsStrings(std::vector<RE::TESForm*> akForms, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer, int noneStringType, std::string nullFormString) {
    std::vector<std::string> descriptions;

    if (noneStringType == 2 && maxCharacters > 0) {
        for (auto* akForm : akForms) {
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = gfuncs::IntToHex(akForm->GetFormID());
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
        }
    }
    else if (noneStringType == 1 && maxCharacters > 0) {
        for (auto* akForm : akForms) {
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = GetFormEditorId(nullptr, akForm, "");
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
        }
    }
    else if (noneStringType == 2) {
        for (auto* akForm : akForms) {
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = gfuncs::IntToHex(akForm->GetFormID());
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
        }
    }
    else if (noneStringType == 1) {
        for (auto* akForm : akForms) {
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description == "" && akForm) {
                description = GetFormEditorId(nullptr, akForm, "");
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
        }
    }
    else if (maxCharacters > 0) {
        for (auto* akForm : akForms) {
            std::string description = GetDescription(akForm, newLineReplacer);
            if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
        }
    }
    else {
        for (auto* akForm : akForms) {
            std::string description = GetDescription(akForm, newLineReplacer);
            std::string name = static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
        }
    }

    if (sortOption == 3 || sortOption == 4) {
        std::sort(descriptions.begin(), descriptions.end());
        if (sortOption == 4) {
            std::reverse(descriptions.begin(), descriptions.end());
        }
    }
    return descriptions;
}

std::vector<std::string> getFormNamesAndDescriptionsAsStrings(RE::BGSListForm* akFormlist, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer, int noneStringType, std::string nullFormString) {
    std::vector<std::string> formNamesAndDescriptions;
    /*std::string name = static_cast<std::string>(gfuncs::GetFormName(akForm, "", "", false));
    formNamesAndDescriptions.push_back(name + "||" + description);*/
    int m = akFormlist->forms.size();

    std::vector<std::string> descriptions;
    if (noneStringType == 2 && maxCharacters > 0) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = gfuncs::IntToHex(form->GetFormID());
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (noneStringType == 1 && maxCharacters > 0) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = GetFormEditorId(nullptr, form, "");
            }
            else if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (noneStringType == 2) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = gfuncs::IntToHex(form->GetFormID());
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (noneStringType == 1) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string description = GetDescription(form, newLineReplacer);
            if (description == "" && form) {
                description = GetFormEditorId(nullptr, form, "");
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (maxCharacters > 0) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string description = GetDescription(form, newLineReplacer);
            if (description.size() > maxCharacters) {
                description = description.substr(0, maxCharacters) + overMaxCharacterSuffix;
            }
            std::string name = static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string description = GetDescription(form, newLineReplacer);
            std::string name = static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, "", false));
            descriptions.push_back(name + "||" + description);
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }

    if (sortOption == 3 || sortOption == 4) {
        std::sort(descriptions.begin(), descriptions.end());
        if (sortOption == 4) {
            std::reverse(descriptions.begin(), descriptions.end());
        }
    }
    return descriptions;
}

std::vector<std::string> GetFormNamesAsStrings(std::vector<RE::TESForm*> akForms, int sortOption, int noneStringType, std::string nullFormString) {
    std::vector<std::string> formNames;

    if (noneStringType == 2) {
        for (auto* akForm : akForms) {
            std::string noName = "";
            if (gfuncs::IsFormValid(akForm)) {
                noName = gfuncs::IntToHex(akForm->GetFormID());
            }
            formNames.push_back(static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, noName)));
        }
    }
    else if (noneStringType == 1) {
        for (auto* akForm : akForms) {
            std::string noName = "";
            if (gfuncs::IsFormValid(akForm)) {
                noName = GetFormEditorId(nullptr, akForm, "");
            }
            formNames.push_back(static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, noName)));
        }
    }
    else {
        for (auto* akForm : akForms) {
            formNames.push_back(static_cast<std::string>(gfuncs::GetFormName(akForm, nullFormString, "")));
        }
    }

    if (sortOption == 1 || sortOption == 2) {
        std::sort(formNames.begin(), formNames.end());
        if (sortOption == 2) {
            std::reverse(formNames.begin(), formNames.end());
        }
    }
    return formNames;
}

std::vector<std::string> GetFormNamesAsStrings(RE::BGSListForm* akFormlist, int sortOption, int noneStringType, std::string nullFormString) {
    std::vector<std::string> formNames;

    int m = akFormlist->forms.size();

    if (noneStringType == 2) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string noName = "";
            if (gfuncs::IsFormValid(form)) {
                noName = gfuncs::IntToHex(form->GetFormID());
            }
            formNames.push_back(static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, noName)));
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else if (noneStringType == 1) {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            std::string noName = "";
            if (gfuncs::IsFormValid(form)) {
                noName = GetFormEditorId(nullptr, form, "");
            }
            formNames.push_back(static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, noName)));
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    else {
        akFormlist->ForEachForm([&](auto* form) {
            //auto* form = &akForm;
            formNames.push_back(static_cast<std::string>(gfuncs::GetFormName(form, nullFormString, "")));
            return RE::BSContainer::ForEachResult::kContinue;
            });
    }

    if (sortOption == 1 || sortOption == 2) {
        std::sort(formNames.begin(), formNames.end());
        if (sortOption == 2) {
            std::reverse(formNames.begin(), formNames.end());
        }
    }
    return formNames;
}

std::vector<std::string> GetFormEditorIdsAsStrings(std::vector<RE::TESForm*> akForms, int sortOption, std::string nullFormString) {
    std::vector<std::string> formNames;

    int m = akForms.size();

    for (int i = 0; i < m; i++) {
        RE::TESForm* akForm = akForms[i];
        std::string name = nullFormString;
        if (gfuncs::IsFormValid(akForm)) {
            name = GetFormEditorId(nullptr, akForm, "");
        }
        formNames.push_back(name);
    }

    if (sortOption == 1 || sortOption == 2) {
        std::sort(formNames.begin(), formNames.end());
        if (sortOption == 2) {
            std::reverse(formNames.begin(), formNames.end());
        }
    }
    return formNames;
}

std::vector<std::string> GetFormEditorIdsAsStrings(RE::BGSListForm* akFormlist, int sortOption, std::string nullFormString) {
    std::vector<std::string> formNames;

    //int m = akFormlist->forms.size();

    akFormlist->ForEachForm([&](auto* form) {
        //auto* form = &akForm;
        std::string name = nullFormString;
        if (gfuncs::IsFormValid(form)) {
            name = GetFormEditorId(nullptr, form, "");
        }
        formNames.push_back(name);
        return RE::BSContainer::ForEachResult::kContinue;
        });

    if (sortOption == 1 || sortOption == 2) {
        std::sort(formNames.begin(), formNames.end());
        if (sortOption == 2) {
            std::reverse(formNames.begin(), formNames.end());
        }
    }
    return formNames;
}

std::vector<std::string> GetLoadedModNamesAsStrings(int sortOption) {
    std::vector<std::string> fileNames;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedModCount();
        for (int i = 0; i < modCount; i++) {
            auto* file = dataHandler->LookupLoadedModByIndex(i);
            if (file) {
                fileNames.push_back(static_cast<std::string>(file->GetFilename()));
            }
        }

        if (sortOption == 1 || sortOption == 2) {
            std::sort(fileNames.begin(), fileNames.end());
            if (sortOption == 2) {
                std::reverse(fileNames.begin(), fileNames.end());
            }
        }
    }
    return fileNames;
}

std::vector<std::string> GetLoadedLightModNamesAsStrings(int sortOption) {
    std::vector<std::string> fileNames;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedLightModCount();
        for (int i = 0; i < modCount; i++) {
            auto* file = dataHandler->LookupLoadedLightModByIndex(i);
            if (file) {
                fileNames.push_back(static_cast<std::string>(file->GetFilename()));
            }
        }

        if (sortOption == 1 || sortOption == 2) {
            std::sort(fileNames.begin(), fileNames.end());
            if (sortOption == 2) {
                std::reverse(fileNames.begin(), fileNames.end());
            }
        }
    }
    return fileNames;
}

std::vector<std::string> GetLoadedModDescriptionsAsStrings(int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<std::string> sfileDescriptions;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedModCount();

        if (newLineReplacer != "" && maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else if (maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else if (newLineReplacer != "") {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(description);
                }
            }
        }

        if (sortOption == 1 || sortOption == 2) {
            std::sort(sfileDescriptions.begin(), sfileDescriptions.end());
            if (sortOption == 2) {
                std::reverse(sfileDescriptions.begin(), sfileDescriptions.end());
            }
        }
    }
    return sfileDescriptions;
}

std::vector<std::string> GetLoadedModNamesAndDescriptionsAsStrings(int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<std::string> sfileDescriptions;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedModCount();

        if (newLineReplacer != "" && maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else if (maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else if (newLineReplacer != "") {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }

        if (sortOption == 3 || sortOption == 4) {
            std::sort(sfileDescriptions.begin(), sfileDescriptions.end());
            if (sortOption == 2) {
                std::reverse(sfileDescriptions.begin(), sfileDescriptions.end());
            }
        }
    }
    return sfileDescriptions;
}

std::vector<std::string> GetLoadedLightModDescriptionsAsStrings(int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<std::string> sfileDescriptions;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedLightModCount();

        if (newLineReplacer != "" && maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else if (maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else if (newLineReplacer != "") {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(description);
                }
            }
        }

        if (sortOption == 1 || sortOption == 2) {
            std::sort(sfileDescriptions.begin(), sfileDescriptions.end());
            if (sortOption == 2) {
                std::reverse(sfileDescriptions.begin(), sfileDescriptions.end());
            }
        }
    }
    return sfileDescriptions;
}

std::vector<std::string> GetLoadedLightModNamesAndDescriptionsAsStrings(int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<std::string> sfileDescriptions;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedLightModCount();

        if (newLineReplacer != "" && maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else if (maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else if (newLineReplacer != "") {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }

        if (sortOption == 1 || sortOption == 2) {
            std::sort(sfileDescriptions.begin(), sfileDescriptions.end());
            if (sortOption == 2) {
                std::reverse(sfileDescriptions.begin(), sfileDescriptions.end());
            }
        }
    }
    return sfileDescriptions;
}

std::vector<std::string> GetAllLoadedModDescriptionsAsStrings(int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<std::string> sfileDescriptions;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedModCount();
        int lightModCount = dataHandler->GetLoadedLightModCount();

        if (newLineReplacer != "" && maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else if (maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else if (newLineReplacer != "") {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(description);
                }
            }
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(description);
                }
            }
        }

        if (sortOption == 1 || sortOption == 2) {
            std::sort(sfileDescriptions.begin(), sfileDescriptions.end());
            if (sortOption == 2) {
                std::reverse(sfileDescriptions.begin(), sfileDescriptions.end());
            }
        }
    }
    return sfileDescriptions;
}

std::vector<std::string> GetAllLoadedModNamesAndDescriptionsAsStrings(int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<std::string> sfileDescriptions;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedModCount();
        int lightModCount = dataHandler->GetLoadedLightModCount();

        //sFileNamesAndDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);

        if (newLineReplacer != "" && maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);

                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else if (maxCharacters > 0) {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    if (description.size() > maxCharacters) {
                        description = (description.substr(0, maxCharacters) + overMaxCharacterSuffix);
                    }
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else if (newLineReplacer != "") {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    gfuncs::String_ReplaceAll(description, "\r", newLineReplacer);
                    gfuncs::String_ReplaceAll(description, "\n", newLineReplacer);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }

            for (int i = 0; i < lightModCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    std::string description = static_cast<std::string>(file->summary);
                    sfileDescriptions.push_back(static_cast<std::string>(file->GetFilename()) + "||" + description);
                }
            }
        }

        if (sortOption == 3 || sortOption == 4) {
            std::sort(sfileDescriptions.begin(), sfileDescriptions.end());
            if (sortOption == 2) {
                std::reverse(sfileDescriptions.begin(), sfileDescriptions.end());
            }
        }
    }
    return sfileDescriptions;
}

std::mutex ObjectReferenceBaseScriptsMutex;
std::unordered_map<RE::FormID, std::vector<std::string>> ObjectReferenceBaseScripts;

struct ObjectRefScriptInitEventSink : public RE::BSTEventSink<RE::TESInitScriptEvent> {
    bool sinkAdded = false;

    RE::BSEventNotifyControl ProcessEvent(const RE::TESInitScriptEvent* event, RE::BSTEventSource<RE::TESInitScriptEvent>*/*source*/) {
        if (!event) {
            //logger::error("ObjectInitEvent doesn't exist");
            return RE::BSEventNotifyControl::kContinue;
        }

        if (IsBadReadPtr(event, sizeof(event))) {
            return RE::BSEventNotifyControl::kContinue;
        }
	
        if (event->objectInitialized) {
            RE::TESObjectREFR* loadedRef = event->objectInitialized.get();
            if (gfuncs::IsFormValid(loadedRef)) {
                RE::TESForm* baseObj = loadedRef->GetBaseObject();
				if (gfuncs::IsFormValid(baseObj)) {
					RE::FormID formId = baseObj->GetFormID(); 
					
					std::vector<std::string> scriptNames;
					
					ObjectReferenceBaseScriptsMutex.lock();
					auto it = ObjectReferenceBaseScripts.find(formId); 
					if (it != ObjectReferenceBaseScripts.end()){
						scriptNames = it->second; 
					}
					ObjectReferenceBaseScriptsMutex.unlock();  
					
					for (std::string& scriptName : scriptNames) {
						if (!gfuncs::IsScriptAttachedToForm(loadedRef, scriptName)){
							logger::debug("attaching script[{}] to objectRef[{}]", scriptName, gfuncs::GetFormNameAndId(loadedRef));
							gfuncs::AttachPapyrusScriptToForm(loadedRef, scriptName.c_str());
						}
					}
				}
            }
        }

        return RE::BSEventNotifyControl::kContinue;
    }
};

ObjectRefScriptInitEventSink* objectRefScriptInitEventSink;

void AddObjectLoadedEventSink() {
	ObjectReferenceBaseScriptsMutex.lock();
    if (!objectRefScriptInitEventSink) { objectRefScriptInitEventSink = new ObjectRefScriptInitEventSink(); }
	
	auto* eventSourceholder = RE::ScriptEventSourceHolder::GetSingleton();
	if (eventSourceholder){
		if (!objectRefScriptInitEventSink->sinkAdded){
			objectRefScriptInitEventSink->sinkAdded = true;
			eventSourceholder->AddEventSink(objectRefScriptInitEventSink); 
		}
	}
	ObjectReferenceBaseScriptsMutex.unlock();
}

std::uint32_t utilRecord = 'UTr7';

bool SaveObjectReferenceBaseScripts(SKSE::SerializationInterface* ssi){
	// std::lock_guard<std::mutex> lock(ObjectReferenceBaseScriptsMutex);
	
	ObjectReferenceBaseScriptsMutex.lock();
	
	if (!ssi->OpenRecord(utilRecord, 1)) {
		logger::error("Failed to open record[{}]", 'UTr7');
		ObjectReferenceBaseScriptsMutex.unlock();
		return false;
	}

	const auto size = ObjectReferenceBaseScripts.size();
	logger::trace("record[{}] ObjectReferenceBaseScripts size[{}]", 'UTr7', size);
	
	if (!ssi->WriteRecordData(size)) {
		logger::error("record[{}] Failed to write size of ObjectReferenceBaseScripts!", 'UTr7');
		ObjectReferenceBaseScriptsMutex.unlock();
		return false;
	}
	
	for (auto& pair : ObjectReferenceBaseScripts){
		auto& v = pair.second;
		auto vSize = v.size(); 
		RE::FormID formId = pair.first; 
		
		if (!ssi->WriteRecordData(formId)) {
			logger::error("record[{}] Failed to write data for formID[{:08X}]", 'UTr7', formId);
			ObjectReferenceBaseScriptsMutex.unlock();
			return false;
		}
		
		if (!ssi->WriteRecordData(vSize)) {
			logger::error("record[{}] Failed to write vSize for formID[{:08X}]", 'UTr7', formId);
			ObjectReferenceBaseScriptsMutex.unlock();
			return false;
		} 
		
		for (std::string scriptName : v){
			if (!serialize::SaveString(utilRecord, ssi, scriptName)){
				logger::error("record[{}] Failed to write scriptName[{}]", 'UTr7', scriptName);
				ObjectReferenceBaseScriptsMutex.unlock();
				return false;
			}
		}
	}
	
	ObjectReferenceBaseScriptsMutex.unlock();
	return true;
}

bool LoadObjectReferenceBaseScripts(SKSE::SerializationInterface* ssi){
	// std::lock_guard<std::mutex> lock(ObjectReferenceBaseScriptsMutex);
	
	ObjectReferenceBaseScriptsMutex.lock();
	
	ObjectReferenceBaseScripts.clear(); 
	
	std::size_t size;

	if (!ssi->ReadRecordData(size)) {
		logger::error("record: [{}] Failed to load size of arr!", 'UTr7');
		ObjectReferenceBaseScriptsMutex.unlock();
		return false;
	}

	logger::trace("load arr size = {}", size);

	for (std::size_t i = 0; i < size; ++i) {
		RE::FormID formID;
		if (!ssi->ReadRecordData(formID)) {
			logger::error("{}: Failed to load formID!", i);
			ObjectReferenceBaseScriptsMutex.unlock();
			return false;
		}

		bool formIdResolved = ssi->ResolveFormID(formID, formID);
		if (!formIdResolved) {
			logger::warn("record[{}] {}: failed to resolve formID[{:x}]", 'UTr7', i, formID);
		}
		
		std::size_t vSize;
		if (!ssi->ReadRecordData(vSize)) {
			logger::error("record: [{}] Failed to load vSize!", 'UTr7');
			ObjectReferenceBaseScriptsMutex.unlock();
			return false;
		} 
		
		std::vector<std::string> v;
		
		for (std::size_t i2 = 0; i2 < vSize; ++i2) {
			bool loadStringSuccess = false;
			std::string scriptName = serialize::LoadString(utilRecord, ssi, loadStringSuccess);
			if (!loadStringSuccess){
				logger::error("record: [{}] Failed to load scriptName!", 'UTr7');
				ObjectReferenceBaseScriptsMutex.unlock();
				return false;
			} 
			v.push_back(scriptName);
			logger::trace("loaded script [{}] on formid[{:08X}]", scriptName, formID);
		}
		
		if (formIdResolved) {
			//init vector for formID
			ObjectReferenceBaseScripts[formID] = v;
		} 
	}
	
	size = ObjectReferenceBaseScripts.size();
	
	ObjectReferenceBaseScriptsMutex.unlock();
	
	logger::trace("new ObjectReferenceBaseScripts size is [{}]", size);
	if (size > 0){ 
		AddObjectLoadedEventSink();
	}
	
	return true;
}

void AttachObjectReferenceScriptToBaseForm(RE::StaticFunctionTag*, std::string scriptName, RE::TESForm* akForm, bool attachToCurrentRefs, bool attachToNewRefs){
	if (!gfuncs::IsFormValid(akForm)){
		logger::warn("akForm doesn't exist");
		return;
	}
	
	if (!gfuncs::ScriptHasParent(scriptName, "ObjectReference")){
		logger::error("scriptName [{}] does not extend ObjectReference, aborting AttachObjectReferenceScriptToBaseForm", scriptName);
		return; //scriptName does not extend ObjectReference
	}
		
	RE::TESObjectREFR* ref = skyrim_cast<RE::TESObjectREFR*>(akForm);
	if (gfuncs::IsFormValid(ref)){
		logger::info("akForm is an objectReference, attaching the scriptName[{}] directly to the ref.", scriptName);
		gfuncs::AttachPapyrusScriptToForm(akForm, scriptName.c_str());
		return;
	}
	
	RE::FormID formId = akForm->GetFormID();
	
	if (attachToCurrentRefs){
		std::vector<RE::TESObjectREFR*> refsToUnattach;
		
		const auto& [allForms, lock] = RE::TESForm::GetAllForms();
		RE::BSReadLockGuard readLock(lock); 
		
		for (auto& [id, form] : *allForms) {
			auto* akRef = form ? form->AsReference() : nullptr;
			if (akRef) {
				RE::TESForm* baseForm = akRef->GetBaseObject(); 
				if (baseForm == akForm){
					refsToUnattach.push_back(akRef);
				}
			}
		}
		
		for (auto* akRef : refsToUnattach){
			if (!gfuncs::IsScriptAttachedToForm(akRef, scriptName)){
				gfuncs::AttachPapyrusScriptToForm(akRef, scriptName.c_str());
			}
		}
	}
	
	if (attachToNewRefs){
		ObjectReferenceBaseScriptsMutex.lock();
		auto it = ObjectReferenceBaseScripts.find(formId);
		std::vector<std::string> v;
		if (it == ObjectReferenceBaseScripts.end()){
			v.push_back(scriptName);
			ObjectReferenceBaseScripts[formId] = v;
		}
		else {
			std::vector<std::string>& vv = it->second;
			if (std::find(vv.begin(), vv.end(), scriptName) == vv.end()){
				vv.push_back(scriptName);
			}
		}
		
		ObjectReferenceBaseScriptsMutex.unlock();
		AddObjectLoadedEventSink();
	}
}

bool StopAttachingObjectReferenceScriptsToNewRefs(RE::StaticFunctionTag*, std::string scriptName, RE::TESForm* akForm){
	if (!gfuncs::IsFormValid(akForm)){
		logger::warn("akForm doesn't exist");
		return false;
	}
	
	ObjectReferenceBaseScriptsMutex.lock();
	auto it = ObjectReferenceBaseScripts.find(akForm->GetFormID());
	if (it != ObjectReferenceBaseScripts.end()){
		auto itt = (std::find(it->second.begin(), it->second.end(), scriptName));
		if (itt != it->second.end()){
			it->second.erase((itt));
		}
	}
	ObjectReferenceBaseScriptsMutex.unlock();
}

bool AttachScriptToForm(RE::StaticFunctionTag*, std::string scriptName, RE::TESForm* akForm, bool allowDuplicates){
	if (!allowDuplicates){
		if (gfuncs::IsScriptAttachedToForm(akForm, scriptName)){
			return false;
		}
	}
	
	return gfuncs::AttachPapyrusScriptToForm(akForm, scriptName.c_str()) != nullptr;
}

bool AttachScriptToAlias(RE::StaticFunctionTag*, std::string scriptName, RE::BGSBaseAlias* akAlias, bool allowDuplicates){
	if (!allowDuplicates){
		if (gfuncs::IsScriptAttachedToAlias(akAlias, scriptName)){
			return false;
		}
	}
	
	return gfuncs::AttachPapyrusScriptToAlias(akAlias, scriptName.c_str()) != nullptr;
}

std::vector<std::string> GetAllScriptsAttachedToForm(RE::StaticFunctionTag*, RE::TESForm* akForm, bool RemoveDuplicates){
	std::vector<std::string> v;
	if (!gfuncs::IsFormValid(akForm)){
		logger::warn("akForm doesn't exist");
		return v;
	}
	
	RE::VMHandle handle = gfuncs::GetHandle(akForm);
	v = gfuncs::GetScriptsAttachedTohandle(handle, RemoveDuplicates);
	
	ObjectReferenceBaseScriptsMutex.lock();
	
	auto it = ObjectReferenceBaseScripts.find(akForm->GetFormID());
	if (it != ObjectReferenceBaseScripts.end()){
		for (std::string scriptName : it->second){
			v.push_back(scriptName);
		}
	}
	
	ObjectReferenceBaseScriptsMutex.unlock();
	
	if (RemoveDuplicates){
		gfuncs::RemoveDuplicates(v);
	}
	
	return v;
}

//E.G using MyMiscScript, returns ["MyMiscScript", "MiscObject", "Form"], if MyMiscScript is attached to akForm.
//Note that swapping out sScriptName for any of the scriptnames in the hierarchy returns the same thing.
std::vector<std::string> GetScriptHierarchyOnForm(RE::StaticFunctionTag*, RE::TESForm* akForm, std::string sScriptName){
	std::vector<std::string> v;
	if (!gfuncs::IsFormValid(akForm)){
		logger::warn("akForm doesn't exist");
		return v;
	}
	
	RE::VMHandle handle = gfuncs::GetHandle(akForm);
	v = gfuncs::GetScriptHierarchyForScriptOnHandle(handle, sScriptName);
	
	//hierarchy not found
	if (v.size() == 0){
		std::vector<std::string> scriptsToCheck; 
		
		ObjectReferenceBaseScriptsMutex.lock();
		
		auto it = ObjectReferenceBaseScripts.find(akForm->GetFormID());
		if (it != ObjectReferenceBaseScripts.end()){
			scriptsToCheck = it->second;
		}
		
		ObjectReferenceBaseScriptsMutex.unlock();
		
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (vm){
			auto scriptChar = sScriptName.c_str();
			
			for (auto& scriptName : scriptsToCheck){
				RE::BSTSmartPointer<RE::BSScript::Object> object = nullptr;
				if (!vm->CreateObject2(scriptName, object) || !object) { 
					continue;
				}
				
				auto* script = object.get();
				if (script) {
					auto info = script->GetTypeInfo();
					if (info) {
						bool scriptNameFound = false;
						//logger::error("info->name = [{}]", info->name);
						v.push_back((std::string)info->name);
						if (_stricmp(scriptChar, info->name.c_str()) == 0){
							scriptNameFound = true;
						}
						
						auto* parentInfo = info->GetParent();
						while (parentInfo){
							v.push_back((std::string)parentInfo->name);
							if (_stricmp(scriptChar, parentInfo->name.c_str()) == 0){
								scriptNameFound = true;
							}
							parentInfo = parentInfo->GetParent();
						}
						if (scriptNameFound){
							return v;
						} 
						else {
							v.clear();
						}
					}
				}
			}
		}
	}
	
	return v;
}

//returns true if the sScriptName is attached to the form and the sParentScriptName exists in the script hierarchy,
//and is higher in the hierarchy than the sScriptName. 
//E.G,  ["MyMiscScript", "MiscObject", "Form"], sScriptName = "MyMiscScript", sParentScriptName = "MiscObject" returns true. 
// switch sScriptName to "MiscObject" and sParentScriptName to "MyMiscScript", returns false.
bool ScriptHasParentOnForm(RE::StaticFunctionTag*, RE::TESForm* akForm, std::string sScriptName, std::string sParentScriptName){
	std::vector<std::string> v = GetScriptHierarchyOnForm(nullptr, akForm, sScriptName);
	auto scriptChar = sScriptName.c_str(); 
	auto parentScriptChar = sParentScriptName.c_str();
	int scriptIndex = -1; 
	int parentScriptIndex = -1; 
	for (int i = 0; i < v.size(); i++){
		std::string script = v[i]; 
		auto c = script.c_str(); 
		if (_stricmp(c, scriptChar) == 0){
			scriptIndex = i;
		}
		else if (_stricmp(c, parentScriptChar) == 0){
			parentScriptIndex = i;
		}
	} 
	
	return (scriptIndex != -1 && parentScriptIndex != -1 && parentScriptIndex > scriptIndex);
}

//returns true if the sScriptName is attached to the form and the sChildScriptName exists in the script hierarchy,
//and is lower in the hierarchy than the sScriptName. 
//E.G,  ["MyMiscScript", "MiscObject", "Form"], sScriptName = "MiscObject", sChildScriptName = "MyMiscScript" returns true. 
// switch sScriptName to "MyMiscScript" and sChildScriptName to "MiscObject", returns false.
bool ScriptHasChildOnForm(RE::StaticFunctionTag*, RE::TESForm* akForm, std::string sScriptName, std::string sChildScriptName){
	std::vector<std::string> v = GetScriptHierarchyOnForm(nullptr, akForm, sScriptName);
	auto scriptChar = sScriptName.c_str(); 
	auto childScriptChar = sChildScriptName.c_str();
	int scriptIndex = -1; 
	int childScriptIndex = -1; 
	for (int i = 0; i < v.size(); i++){
		std::string script = v[i]; 
		auto c = script.c_str(); 
		if (_stricmp(c, scriptChar) == 0){
			scriptIndex = i;
		}
		else if (_stricmp(c, childScriptChar) == 0){
			childScriptIndex = i;
		}
	} 
	
	return (scriptIndex != -1 && childScriptIndex != -1 && childScriptIndex > scriptIndex);
}

bool IsScriptAttachedToForm(RE::StaticFunctionTag*, std::string scriptName, RE::TESForm* akForm){
	bool attached = gfuncs::IsScriptAttachedToForm(akForm, scriptName);
	if (!attached){
		if (gfuncs::IsFormValid(akForm)){
			RE::FormID formID = akForm->GetFormID();
			ObjectReferenceBaseScriptsMutex.lock();
			auto it = ObjectReferenceBaseScripts.find(formID);
			if (it != ObjectReferenceBaseScripts.end()){
				attached = std::find(it->second.begin(), it->second.end(), scriptName) != it->second.end();
			}
			ObjectReferenceBaseScriptsMutex.unlock();
		}
	}
	return attached;
}

std::vector<std::string> GetAllScriptsAttachedToAlias(RE::StaticFunctionTag*, RE::BGSBaseAlias* akAlias, bool RemoveDuplicates){
	if (!akAlias){
		std::vector<std::string> v;
		logger::warn("akAlias doesn't exist");
		return v;
	}
	
	RE::VMHandle handle = gfuncs::GetHandle(akAlias);
	return gfuncs::GetScriptsAttachedTohandle(handle, RemoveDuplicates);
}

//E.G using MyAliasReferenceAliasScript, returns ["MyAliasReferenceAliasScript", "ReferenceAlias", "Alias"], if MyAliasReferenceAliasScript is attached to akAlias.
//Note that swapping out sScriptName for any of the scriptnames in the hierarchy returns the same thing.
std::vector<std::string> GetScriptHierarchyOnAlias(RE::StaticFunctionTag*, RE::BGSBaseAlias* akAlias, std::string sScriptName){
	std::vector<std::string> v;
	if (!(akAlias)){
		logger::warn("akForm doesn't exist");
		return v;
	}
	
	RE::VMHandle handle = gfuncs::GetHandle(akAlias);
	return gfuncs::GetScriptHierarchyForScriptOnHandle(handle, sScriptName);
}

bool ScriptHasParentOnAlias(RE::StaticFunctionTag*, RE::BGSBaseAlias* akAlias, std::string sScriptName, std::string sParentScriptName){
	if (!(akAlias)){
		logger::warn("akForm doesn't exist");
		return false;
	}
	
	RE::VMHandle handle = gfuncs::GetHandle(akAlias);
	return gfuncs::ScriptHasParentOnHandle(handle, sScriptName, sParentScriptName);
}

bool ScriptHasChildOnAlias(RE::StaticFunctionTag*, RE::BGSBaseAlias* akAlias, std::string sScriptName, std::string sChildScriptName){
	if (!(akAlias)){
		logger::warn("akForm doesn't exist");
		return false;
	}
	
	RE::VMHandle handle = gfuncs::GetHandle(akAlias);
	return gfuncs::ScriptHasChildOnHandle(handle, sScriptName, sChildScriptName);
}

bool IsScriptAttachedToAlias(RE::StaticFunctionTag*, std::string scriptName, RE::BGSBaseAlias* akAlias){
	return gfuncs::IsScriptAttachedToAlias(akAlias, scriptName);
}

std::string GetThisScriptName(RE::BSScript::Internal::VirtualMachine* vm, const RE::VMStackID stackID, RE::StaticFunctionTag* functionTag) {
	return gfuncs::GetCallingScriptName(vm, stackID, "DbSkseFunctions");
} 

std::string GetThisFunctionName(RE::BSScript::Internal::VirtualMachine* vm, const RE::VMStackID stackID, RE::StaticFunctionTag* functionTag) {
	return gfuncs::GetCallingScriptFunction(vm, stackID, "DbSkseFunctions");
} 

std::string GetClipBoardText(RE::StaticFunctionTag*) {
    std::string result;
    if (!OpenClipboard(nullptr)) {
        return result;
    }
    if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
        if (auto* wide = static_cast<const wchar_t*>(GlobalLock(data))) {
            int len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
            if (len > 1) {
                result.resize(len - 1);
                WideCharToMultiByte(CP_UTF8, 0, wide, -1, result.data(), len, nullptr, nullptr);
            }
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    return result;
}

bool SetClipBoardText(RE::StaticFunctionTag*, std::string text) {
    int wideLen = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (wideLen <= 0) {
        return false;
    }
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, wideLen * sizeof(wchar_t));
    if (!memory) {
        return false;
    }
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, static_cast<wchar_t*>(GlobalLock(memory)), wideLen);
    GlobalUnlock(memory);

    if (!OpenClipboard(nullptr)) {
        GlobalFree(memory);
        return false;
    }
    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, memory)) { //on success the clipboard owns memory
        GlobalFree(memory);
        CloseClipboard();
        return false;
    }
    CloseClipboard();
    return true;
}

bool IsWhiteSpace(RE::StaticFunctionTag*, std::string s) {
    return !s.empty() && std::isspace(static_cast<unsigned char>(s[0]));
}

int CountWhiteSpaces(RE::StaticFunctionTag*, std::string s) {
    int spaces = std::count_if(s.begin(), s.end(), [](unsigned char c) { return std::isspace(c); });
    return spaces;
}

std::string RemoveWhiteSpaces(RE::StaticFunctionTag*, std::string s){
	return gfuncs::RemoveWhiteSpace(s);
}

std::string StringReplace(RE::StaticFunctionTag*, std::string targetStr, std::string searchStr, std::string replaceStr, int count, int startIndex){
	return gfuncs::StringReplace(targetStr, searchStr, replaceStr, count, startIndex);
}

std::vector<std::string> StringReplaceInArray(RE::StaticFunctionTag*, std::vector<std::string> arr, std::string searchStr, std::string replaceStr, int count, int startIndex){
	return gfuncs::StringReplaceInArray(arr, searchStr, replaceStr, count, startIndex);
}

std::vector<std::string> SortStringArray(RE::StaticFunctionTag*, std::vector<std::string> strings, bool descending){
	return gfuncs::SortStringArray(strings, descending); 
}

std::string JoinStrings(RE::StaticFunctionTag*, std::vector<std::string> arr, std::string delim){
	return gfuncs::JoinStrings(arr, delim);
}

std::string JoinStringsClamped(RE::StaticFunctionTag*, std::vector<std::string> arr, std::string delim, int startIndex, int endIndex){
	return gfuncs::JoinStringsClamped(arr, delim, startIndex, endIndex);
}

std::string AddStringBeforeCapsInString(RE::StaticFunctionTag*, std::string s, std::string toAdd, std::vector<std::string> ignoredStringsList) {
	return gfuncs::AddStringBeforeCapsInString(s, toAdd, ignoredStringsList);
}

//go down the list and combine each arra_A element with arra_B element seperated by the seperator. 
//E.G, array_A[0] = "apples" array_A[1] = "oranges" array_B[0] = "pears" array_B[1] = "dates" seperator = "/"
//returns a string array where [0] = "apples/pears" [1] = "oranges/dates"
std::vector<std::string> CombineStringElements(RE::StaticFunctionTag*, std::vector<std::string> array_A, std::vector<std::string> array_B, std::string seperator){
	std::vector<std::string> v;
	auto aSize = array_A.size();
	auto bSize = array_B.size();
	auto minSize = aSize < bSize ? aSize : bSize;
	
	for (std::uint32_t i = 0; i < minSize; i++){
		std::string s = array_A[i] + seperator + array_B[i];
		v.push_back(s);
	}
	
	if (aSize > bSize){
		for (std::uint32_t i = minSize; i < aSize; i++){
			v.push_back(array_A[i]);
		}
	}
	else if (bSize > aSize){
		for (std::uint32_t i = minSize; i < bSize; i++){
			v.push_back(array_B[i]);
		}
	}
	
	return v;
}

std::vector<std::string> GetStringIndexes(RE::StaticFunctionTag*, std::vector<int> indexes, std::vector<std::string> strings, std::string outOfBoundsString){
	std::vector<std::string> v;
	
	int size = strings.size();
	for (int i : indexes){
		if (i < 0 || i >= size){
			v.push_back(outOfBoundsString);
		}
		else {
			v.push_back(strings[i]);
		}
	}
	return v;
}

// string[] function GetStringsThatContain(string[] arr, string searchStr, int foundIndex = -1) Global Native
std::vector<std::string> GetStringsThatContain(RE::StaticFunctionTag*, std::vector<std::string> arr, std::string searchStr, int foundIndex){
	std::vector<std::string> v; 
	if (searchStr.empty()){
		return v;
	}
	
	for (std::string s : arr){
		int index = gfuncs::StringFind(s, searchStr);
		if (index > -1){
			if (index == foundIndex || foundIndex < 0){
				v.push_back(s);
			}
		}
	}
	
	return v;
}

// For each string in arr: if it's in keys (ignoring case), returns the string at the same index in values.
// Otherwise notFoundPrefix + the string, with spaces added before capital letters if addSpacesBeforeCaps.
// Empty strings stay empty. If a key is listed twice, the first one is used.
std::vector<std::string> GetMappedStrings(RE::StaticFunctionTag*, std::vector<std::string> arr, std::vector<std::string> keys, std::vector<std::string> values, std::string notFoundPrefix, bool addSpacesBeforeCaps) {
	std::unordered_map<std::string, size_t> indexByLowerKey;
	indexByLowerKey.reserve(keys.size());
	size_t count = std::min(keys.size(), values.size());
	for (size_t i = 0; i < count; i++) {
		std::string lower = keys[i];
		gfuncs::ConvertToLowerCase(lower);
		indexByLowerKey.try_emplace(std::move(lower), i);
	}

	std::vector<std::string> result;
	result.reserve(arr.size());
	for (const std::string& s : arr) {
		if (s.empty()) {
			result.emplace_back();
			continue;
		}

		std::string lower = s;
		gfuncs::ConvertToLowerCase(lower);
		auto it = indexByLowerKey.find(lower);
		if (it != indexByLowerKey.end() && !values[it->second].empty()) {
			result.push_back(values[it->second]);
			continue;
		}

		result.push_back(notFoundPrefix + (addSpacesBeforeCaps ? gfuncs::AddStringBeforeCapsInString(s, " ", {}) : s));
	}
	return result;
}

// int Function FindInStringArray(string[] arr, string searchStr, bool last = false) Global Native
int FindInStringArray(RE::StaticFunctionTag*, std::vector<std::string> arr, std::string searchStr, int foundIndex, bool last){
	if (searchStr.empty()){
		return -1;
	}
	
	if (!last){
		for (int i = 0; i < arr.size(); i++){
			std::string s = arr[i];
			int index = gfuncs::StringFind(s, searchStr);
			if (index > -1){
				if (index == foundIndex || foundIndex < 0){
					return i;
				}
			}
		}
	}
	else {
		for (int i = arr.size() - 1; i >= 0; i--){
			std::string s = arr[i];
			int index = gfuncs::StringFind(s, searchStr);
			if (index > -1){
				if (index == foundIndex || foundIndex < 0){
					return i;
				}
			}
		}
	}
	
	return -1;
}

inline constexpr std::array<std::string_view, 20> numTextOnes{
	"zero", "one", "two", "three", "four", "five",
	"six", "seven", "eight", "nine", "ten",
	"eleven", "twelve", "thirteen", "fourteen",
	"fifteen", "sixteen", "seventeen", "eighteen", "nineteen"
};

inline constexpr std::array<std::string_view, 10> numTextTens{
	"", "", "twenty", "thirty", "forty", "fifty",
	"sixty", "seventy", "eighty", "ninety"
};

inline constexpr std::array<std::string_view, 5> numTextScales{
	"", "thousand", "million", "billion", "trillion"
};

inline std::string IntToTextUnderThousand(std::uint16_t number){
	if (number < 20) {
		return std::string(numTextOnes[number]);
	}

	if (number < 100) {
		std::string result(numTextTens[number / 10]);

		if (number % 10 != 0) {
			result += "-" + std::string(numTextOnes[number % 10]);
		}

		return result;
	}

	std::string result(numTextOnes[number / 100]);
	result += " hundred";

	const auto remainder = number % 100;

	if (remainder != 0) {
		result += " and ";
		result += IntToTextUnderThousand(
			static_cast<std::uint16_t>(remainder)
		);
	}

	return result;
}

inline std::string IntToText(std::int64_t number){
	if (number == 0) {
		return "zero";
	}

	// Avoid overflow when negating INT64_MIN.
	const bool negative = number < 0;

	std::uint64_t remaining = negative
		? static_cast<std::uint64_t>(-(number + 1)) + 1
		: static_cast<std::uint64_t>(number);

	std::string result;

	if (negative) {
		result = "negative ";
	}

	std::array<std::uint16_t, 7> groups{};
	std::size_t groupCount = 0;

	while (remaining > 0) {
		groups[groupCount++] =
			static_cast<std::uint16_t>(remaining % 1000);

		remaining /= 1000;
	}

	bool hasPreviousGroup = false;

	for (std::size_t i = groupCount; i-- > 0;) {
		if (groups[i] == 0) {
			continue;
		}

		if (hasPreviousGroup) {
			result += " ";
		}

		// British convention: "one thousand and one"
		// rather than "one thousand one".
		if (hasPreviousGroup && i == 0 && groups[i] < 100) {
			result += "and ";
		}

		result += IntToTextUnderThousand(groups[i]);

		if (i > 0) {
			result += " ";
			result += numTextScales[i];
		}

		hasPreviousGroup = true;
	}

	return result;
}

inline std::string DoubleToText(double number, int decimalPlaces = -1){
	if (!std::isfinite(number)) {
		return number != number
			? "not a number"
			: (number < 0 ? "negative infinity" : "infinity");
	}

	// Convert the integer portion.
	const bool negative = std::signbit(number);

	long double absolute = std::fabs(
		static_cast<long double>(number)
	);

	if (absolute >
		static_cast<long double>(
			std::numeric_limits<std::int64_t>::max()
		)) {
		return "number out of range";
	}

	const auto integerPart =
		static_cast<std::int64_t>(absolute);

	long double fraction = absolute - integerPart;

	std::string result = IntToText(integerPart);

	// No fractional component.
	if (fraction == 0.0L) {
		return negative && integerPart == 0
			? "negative zero"
			: result;
	}

	result += " point";

	// Automatically determine decimal precision when unspecified.
	if (decimalPlaces < 0) {
		decimalPlaces = 6;
	}

	// Limit precision to avoid unreasonable output.
	decimalPlaces = std::min(decimalPlaces, 15);

	for (int i = 0; i < decimalPlaces; ++i) {
		fraction *= 10.0L;

		const int digit = static_cast<int>(fraction);

		result += " ";
		result += numTextOnes[std::clamp(digit, 0, 9)];

		fraction -= digit;

		if (fraction < 1e-12L) {
			break;
		}
	}

	if (negative && integerPart == 0) {
		result.insert(0, "negative ");
	}

	return result;
}

struct ParsedNumber
{
	long double value = 0.0L;
	bool isFloat = false;
	int decimalPlaces = 0;
};

inline std::optional<ParsedNumber> TextToNumber(std::string text){
	static const std::unordered_map<std::string, int> values{
		{"zero", 0}, {"one", 1}, {"two", 2},
		{"three", 3}, {"four", 4}, {"five", 5},
		{"six", 6}, {"seven", 7}, {"eight", 8},
		{"nine", 9}, {"ten", 10}, {"eleven", 11},
		{"twelve", 12}, {"thirteen", 13}, {"fourteen", 14},
		{"fifteen", 15}, {"sixteen", 16}, {"seventeen", 17},
		{"eighteen", 18}, {"nineteen", 19},
		{"twenty", 20}, {"thirty", 30}, {"forty", 40},
		{"fifty", 50}, {"sixty", 60}, {"seventy", 70},
		{"eighty", 80}, {"ninety", 90}
	};

	// Normalize text.
	std::transform(text.begin(), text.end(), text.begin(),
		[](unsigned char c) {
			return static_cast<char>(std::tolower(c));
		});

	std::replace(text.begin(), text.end(), '-', ' ');

	// Tokenize.
	std::vector<std::string> tokens;
	std::string token;

	for (char c : text) {
		if (std::isspace(static_cast<unsigned char>(c))) {
			if (!token.empty()) {
				tokens.push_back(std::move(token));
				token.clear();
			}
		}
		else {
			token += c;
		}
	}

	if (!token.empty()) {
		tokens.push_back(std::move(token));
	}

	if (tokens.empty()) {
		return std::nullopt;
	}

	ParsedNumber result;

	std::size_t index = 0;
	bool negative = false;

	if (tokens[index] == "negative" || tokens[index] == "minus") {
		negative = true;

		if (++index >= tokens.size()) {
			return std::nullopt;
		}
	}

	// Parse integer portion.
	std::uint64_t total = 0;
	std::uint64_t current = 0;

	bool foundNumber = false;
	bool foundPoint = false;

	for (; index < tokens.size(); ++index) {
		const auto& word = tokens[index];

		if (word == "point") {
			foundPoint = true;
			++index;
			break;
		}

		if (word == "and") {
			continue;
		}

		if (auto it = values.find(word); it != values.end()) {
			current += it->second;
			foundNumber = true;
		}
		else if (word == "hundred") {
			if (current == 0 || current > 9) {
				return std::nullopt;
			}

			current *= 100;
		}
		else if (word == "thousand") {
			if (current == 0) {
				return std::nullopt;
			}

			total += current * 1000;
			current = 0;
		}
		else if (word == "million") {
			if (current == 0) {
				return std::nullopt;
			}

			total += current * 1000000;
			current = 0;
		}
		else if (word == "billion") {
			if (current == 0) {
				return std::nullopt;
			}

			total += current * 1000000000ULL;
			current = 0;
		}
		else if (word == "trillion") {
			if (current == 0) {
				return std::nullopt;
			}

			total += current * 1000000000000ULL;
			current = 0;
		}
		else {
			return std::nullopt;
		}

		if (total > 9223372036854775808ULL) {
			return std::nullopt;
		}
	}

	total += current;

	if (!foundNumber || total > 9223372036854775808ULL) {
		return std::nullopt;
	}

	long double value = static_cast<long double>(total);

	// Parse decimal portion.
	if (foundPoint) {
		result.isFloat = true;

		if (index >= tokens.size()) {
			return std::nullopt;
		}

		long double multiplier = 0.1L;

		for (; index < tokens.size(); ++index) {
			auto it = values.find(tokens[index]);

			// Decimal digits must be spoken individually.
			if (it == values.end() || it->second < 0 || it->second > 9) {
				return std::nullopt;
			}

			value += static_cast<long double>(it->second) * multiplier;

			multiplier *= 0.1L;
			++result.decimalPlaces;
		}
	}

	if (negative) {
		value = -value;
	}

	result.value = value;

	return result;
}

enum class NumType{kInt, kFloat, kString};

NumType GetNumType(std::string s){
	std::string sInts = "0123456789";
	int periodCount = 0;
	
	for (int i = 0; i < s.size(); i++){
		auto c = s.at(i);
		if (c == '.'){
			periodCount++;
			if (periodCount > 1){
				return NumType::kString;
			}
		}
		else if (sInts.find(c) == std::string::npos){
			return NumType::kString;
		}
	}
	
	return periodCount == 1 ? NumType::kFloat : NumType::kInt;
}

int GetNumOfDecimals(std::string sFloat){
	auto i = sFloat.rfind('.');
	if (i == std::string::npos){
		return 0;
	}
	return sFloat.size() - 1 - i;
}

std::string ConvertNumberStringToEnglishText(RE::StaticFunctionTag*, std::string numString, int capsType){
	std::string s; 
	
	if (GetNumType(numString) == NumType::kFloat){
		// s = DoubleToText(std::stod(numString));
		auto result = gfuncs::ParseNumber<double>(numString);
		s = result ? DoubleToText(result.value()) : "";
	}
	else{
		// s = IntToText(std::stoll(numString));
		auto result = gfuncs::ParseNumber<double>(numString);
		s = result ? IntToText(result.value()) : "";
	}
	
	if (!s.empty()){
		if (capsType >= 1){
			s[0] = std::toupper(s[0]);
		}
		
		if (capsType == 2){
			bool isSpace = false;
			for (std::uint32_t i = 1; i < s.size(); i++){
				if (std::isspace(static_cast<unsigned char>(s[i]) != isSpace)){
					isSpace = !isSpace;
					if (!isSpace){ //went from whitespace to none whitespace, E.G s[i] is the start of a new word.
						s[i] = std::toupper(s[i]);
					}
				}
			}
		}
	}
	
	return s;
}


int ConvertEnglishTextToInt(RE::StaticFunctionTag*, std::string text){
	auto parsed = TextToNumber(text);
	if (parsed){
		return int(parsed->value);
	}
	
	return 0;
}

float ConvertEnglishTextToFloat(RE::StaticFunctionTag*, std::string text){
	auto parsed = TextToNumber(text);
	if (parsed){
		return float(parsed->value);
	}
	
	return 0;
}

std::vector<std::string> CreateSequentialStringArray(RE::StaticFunctionTag*, int size, std::string startValue, float step, bool up) {
	logger::trace("size[{}] startValue[{}] step[{}] up[{}]", size,  startValue, step, up);
	
	if (size <= 0){
		return std::vector<std::string>();
	}
	
	std::vector<std::string> v(size);
	auto numType = GetNumType(startValue);
	int iStep = int(step);
	
	if (numType == NumType::kInt){
		// int iStartValue = std::stoi(startValue);
		auto result = gfuncs::ParseNumber<int>(startValue);
		int iStartValue = result ? result.value() : 0;
		
		v[0] = startValue;
		
		if (up){
			for (int i = 1; i < size; ++i) {
				v[i] = std::to_string(iStartValue + (i * iStep)); 
			}
		}
		else {
			for (int i = 1; i < size; ++i) {
				v[i] = std::to_string(iStartValue - (i * iStep)); 
			}
		}
	}
	else if (numType == NumType::kFloat){
		// float fStartValue = std::stof(startValue);
		auto result = gfuncs::ParseNumber<float>(startValue);
		float fStartValue = result ? result.value() : 0;
		
		float value = 2.5f;

		int precision = GetNumOfDecimals(startValue);
		
		std::string s = std::format("{:.2f}", value);

		v[0] = startValue;
		
		if (up){
			for (int i = 1; i < size; ++i) {
				v[i] = std::format("{:.{}f}", fStartValue + (float(i) * step), precision);
			}
		}
		else {
			for (int i = 1; i < size; ++i) {
				v[i] = std::format("{:.{}f}", fStartValue - (float(i) * step), precision);
			}
		}
	}
	else {
		auto parsed = TextToNumber(startValue);

		long double start = 0;
		int precision = 0;
		
		if (parsed) {
			start = parsed->value;
			precision = parsed->decimalPlaces;
		}

		if (up){
			for (int i = 0; i < size; ++i) {
				long double value = start + (static_cast<long double>(i) * step);
				v[i] = DoubleToText( static_cast<double>(value), precision);
			}
		}
		else {
			for (int i = 0; i < size; ++i) {
				long double value = start - (static_cast<long double>(i) * step);
				v[i] = DoubleToText(static_cast<double>(value), precision);
			}
		}
	}
	
    return v;
}

std::vector<int> CreateSequentialIntArray(RE::StaticFunctionTag*, int size, int startValue, int step, bool up) {
	if (size <= 0){
		return std::vector<int>();
	}
	
    std::vector<int> v(size);
	v[0] = startValue;
	
	if (up){
		for (int i = 1; i < size; ++i) {
			v[i] = startValue + (i * step); 
		}
	}
	else {
		for (int i = 1; i < size; ++i) {
			v[i] = startValue - (i * step); 
		}
	}
    return v;
}

std::vector<float> CreateSequentialFloatArray(RE::StaticFunctionTag*, int size, float startValue, float step, bool up) {
	if (size <= 0){
		return std::vector<float>();
	}
	
    std::vector<float> v(size);
	v[0] = startValue;
	
	if (up){
		for (float i = 1; i < size; ++i) {
			v[i] = startValue + (i * step); 
		}
	}
	else {
		for (float i = 1; i < size; ++i) {
			v[i] = startValue - (i * step); 
		}
	}
    return v;
}

bool ModHasFormType(RE::StaticFunctionTag*, std::string modName, int formType) {
    logger::trace("modName[{}] formType[{}]", modName, formType);

	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (!dataHandler) {
        logger::error("couldn't get dataHandler");
        return false;
    }

    auto* modFile = dataHandler->LookupModByName(modName);
    if (!modFile) {
        logger::error("mod [{}] not loaded", modName);
        return false;
    }

    RE::BSTArray<RE::TESForm*>* formArray = &(dataHandler->GetFormArray(static_cast<RE::FormType>(formType)));

    int ic = 0;
    for (RE::BSTArray<RE::TESForm*>::iterator it = formArray->begin(); it != formArray->end() && ic < formArray->size(); it++, ic++) {
        RE::TESForm* akForm = *it;

        if (gfuncs::IsFormValid(akForm)) {
            if (modFile->IsFormInMod(akForm->GetFormID())) {
                return true;
            }
        }
    }
    return false;
}

std::string GetFormEditorId(RE::StaticFunctionTag*, RE::TESForm* akForm, std::string nullFormString) {
    if (!gfuncs::IsFormValid(akForm)) {
        return nullFormString;
    }
    else {
        std::string editorId = gfuncs::SafeString(akForm->GetFormEditorID());
        if (editorId == "") {
            editorId = clib_util::editorID::get_editorID(akForm);
        }
        return editorId;
    }
}

std::vector<RE::BSFixedString> GetFormEditorIds(RE::StaticFunctionTag*, std::vector<RE::TESForm*> akForms, int sortOption, std::string nullFormString) {
    std::vector<RE::BSFixedString> formNames;
    if (akForms.size() == 0) {
        logger::warn("akForms is size 0");
        return formNames;
    }

    std::vector<std::string> sFormNames = GetFormEditorIdsAsStrings(akForms, sortOption, nullFormString);
    std::copy(sFormNames.begin(), sFormNames.end(), std::back_inserter(formNames));

    return formNames;
}

std::vector<RE::BSFixedString> GetFormEditorIdsFromList(RE::StaticFunctionTag*, RE::BGSListForm* akFormlist, int sortOption, std::string nullFormString) {
    std::vector<RE::BSFixedString> formNames;
    if (!akFormlist) {
        logger::warn("akFormlist doesn't exist");
        return formNames;
    }

    std::vector<std::string> sFormNames = GetFormEditorIdsAsStrings(akFormlist, sortOption, nullFormString);
    std::copy(sFormNames.begin(), sFormNames.end(), std::back_inserter(formNames));

    return formNames;
}

std::vector<RE::TESForm*> SortFormArray(RE::StaticFunctionTag*, std::vector<RE::TESForm*> akForms, int sortOption) {
    if (akForms.size() == 0) {
        return akForms;
    }

    std::vector<RE::TESForm*> returnForms;

    if (sortOption == 1 || sortOption == 2) { //sort by form name
        std::vector<std::string> formNames;
        std::map<std::string, std::vector<RE::TESForm*>> formNamesMap;

        for (int i = 0; i < akForms.size(); i++) {
            auto* akForm = akForms[i];
            std::string formName = static_cast<std::string>(gfuncs::GetFormName(akForm, "", "", false));
            formNames.push_back(formName);
            auto it = formNamesMap.find(formName);
            if (it == formNamesMap.end()) {
                std::vector<RE::TESForm*> formNameForms;
                formNameForms.push_back(akForm);
                formNamesMap[formName] = formNameForms;
            }
            else {
                auto& formNameForms = it->second;
                formNameForms.push_back(akForm);
            }
        }
        std::sort(formNames.begin(), formNames.end());
        if (sortOption == 2) {
            std::reverse(formNames.begin(), formNames.end());
        }
        formNames.erase(std::unique(formNames.begin(), formNames.end()), formNames.end());

        for (int i = 0; i < formNames.size(); i++) {
            auto it = formNamesMap.find(formNames[i]);
            if (it != formNamesMap.end()) {
                auto& v = it->second;
                for (auto* akForm : v) {
                    returnForms.push_back(akForm);
                }
            }
        }
    }
    else if (sortOption == 3 || sortOption == 4) { //sort by editorId
        std::vector<std::string> formNames;
        std::map<std::string, std::vector<RE::TESForm*>> formNamesMap;

        for (int i = 0; i < akForms.size(); i++) {
            auto* akForm = akForms[i];
            std::string formName = "";
            if (gfuncs::IsFormValid(akForm)) {
                formName = GetFormEditorId(nullptr, akForm, "");
            }

            formNames.push_back(formName);
            auto it = formNamesMap.find(formName);
            if (it == formNamesMap.end()) {
                std::vector<RE::TESForm*> formNameForms;
                formNameForms.push_back(akForm);
                formNamesMap[formName] = formNameForms;
            }
            else {
                auto& formNameForms = it->second;
                formNameForms.push_back(akForm);
            }
        }
        std::sort(formNames.begin(), formNames.end());
        if (sortOption == 4) {
            std::reverse(formNames.begin(), formNames.end());
        }
        formNames.erase(std::unique(formNames.begin(), formNames.end()), formNames.end());

        for (int i = 0; i < formNames.size(); i++) {
            auto it = formNamesMap.find(formNames[i]);
            if (it != formNamesMap.end()) {
                auto& v = it->second;
                for (auto* akForm : v) {
                    returnForms.push_back(akForm);
                }
            }
        }
    }
    else { //sort by form id
        std::vector<int> formIds;
        std::map<int, std::vector<RE::TESForm*>> formIdsMap;

        for (int i = 0; i < akForms.size(); i++) {
            auto* akForm = akForms[i];
			int formID = gfuncs::IsFormValid(akForm, false, false) ? akForm->GetFormID() : 0;
            formIds.push_back(formID);
            auto it = formIdsMap.find(formID);
            if (it == formIdsMap.end()) {
                std::vector<RE::TESForm*> formIdForms;
                formIdForms.push_back(akForm);
                formIdsMap[formID] = formIdForms;
            }
            else {
                auto& formIdForms = it->second;
                formIdForms.push_back(akForm);
            }
        }
        std::sort(formIds.begin(), formIds.end());
        if (sortOption == 6) {
            std::reverse(formIds.begin(), formIds.end());
        }

        formIds.erase(std::unique(formIds.begin(), formIds.end()), formIds.end());

        for (int i = 0; i < formIds.size(); i++) {
            auto it = formIdsMap.find(formIds[i]);
            if (it != formIdsMap.end()) {
                auto& v = it->second;
                for (auto* akForm : v) {
                    returnForms.push_back(akForm);
                }
            }
        }
    }

    return returnForms;
}

std::vector<RE::TESForm*> FormListToArray(RE::StaticFunctionTag*, RE::BGSListForm* akFormlist, int sortOption) {
    std::vector<RE::TESForm*> returnForms;
    if (!gfuncs::IsFormValid(akFormlist)) {
        logger::warn("akFormlist doesn't exist");
        return returnForms;
    }

    akFormlist->ForEachForm([&](RE::TESForm* form) {
		if (gfuncs::IsFormValid(form, false, false)){
			returnForms.push_back(form);
		}
        
        return RE::BSContainer::ForEachResult::kContinue;
	});
	
    if (sortOption >= 1 && sortOption <= 6) {
        return SortFormArray(nullptr, returnForms, sortOption);
    }
    else {
        return returnForms;
    }
}

void AddFormsToList(RE::StaticFunctionTag*, std::vector<RE::TESForm*> akForms, RE::BGSListForm* akFormlist) {
    if (!akFormlist) {
        logger::warn("akFormlist doesn't exist");
        return;
    }

    int m = akForms.size();

    if (m == 0) {
        logger::warn("akForms size is 0");
        return;
    }

    for (auto* akForm : akForms) {
        if (gfuncs::IsFormValid(akForm)) {
            akFormlist->AddForm(akForm);
        }
    }
}

std::string GetEffectsDescriptions(RE::BSTArray<RE::Effect*> effects) {
    std::string description = "";

    for (int i = 0; i < effects.size(); i++) {
        RE::Effect* effect = effects[i];
        if (effect) {
            std::string s = (static_cast<std::string>(effect->baseEffect->magicItemDescription));
            std::vector<std::string> values = {
                std::format("{:.0f}", effect->GetMagnitude()),
                std::format("{:.0f}", float(effect->GetDuration())),
                std::format("{:.0f}", float(effect->GetArea()))
            };
            gfuncs::String_ReplaceAll(s, magicDescriptionTags, values);
            description += (s + " ");
        }
    }
    return description;
}

std::string GetMagicItemDescription(RE::MagicItem* magicItem) {
    if (gfuncs::IsFormValid(magicItem)) {
        logger::trace("{}", magicItem->GetName());
        return GetEffectsDescriptions(magicItem->effects);
    }
    return "";
}

namespace descriptionHook {

	namespace {
		//TESDescription::GetDescription is NOT virtual -- the vtable ends at CopyComponent
		//(slot 03) -- so it cannot be vtable hooked. But because it is non virtual there is
		//exactly one copy of it in the exe and every form type's description goes through
		//it, so this single entry hook covers Books, Weapons, Perks and the rest at once.
		//
		//SKSE's Trampoline::write_branch is NOT usable here: it is a one way redirect that
		//returns a stub pointing back at our own thunk, so calling through it recurses until
		//the stack dies. MinHook builds a real detour holding the displaced instructions,
		//so originalFn is a genuine chain.
		using GetDescription_t = void (*)(RE::TESDescription*, RE::BSString&, RE::TESForm*, std::uint32_t);

		GetDescription_t originalFn = nullptr;

		std::unordered_map<RE::TESDescription*, RE::FormID> descOwners;
		std::unordered_map<RE::FormID, std::string>         descOverrides;
		std::shared_mutex                                   descMutex;

		//The game asks for descriptions while building inventory and magic menu lists, so
		//the common case (nothing overridden) must not touch the mutex at all.
		std::atomic<bool> hasAnyOverride{ false };
		std::atomic<bool> installed{ false };

		std::once_flag installOnce;

		void DetourGetDescription(RE::TESDescription* self, RE::BSString& out,
		                          RE::TESForm* parent, std::uint32_t fieldType)
		{
			//let the game fill `out` first, then replace it -- conservative, and it keeps
			//whatever side effects GetDescription has. If you would rather skip the file
			//read when an override exists, move this below the lookup and only call it
			//when haveReplacement is false.
			if (originalFn) {
				originalFn(self, out, parent, fieldType);
			}

			if (!hasAnyOverride.load(std::memory_order_acquire) || !self) {
				return;
			}

			std::string replacement;
			bool haveReplacement = false;

			{
				std::shared_lock lock(descMutex);

				auto owner = descOwners.find(self);
				if (owner != descOwners.end()) {
					auto ovr = descOverrides.find(owner->second);
					if (ovr != descOverrides.end()) {
						//copy out so the game's BSString allocator never runs under our lock
						replacement = ovr->second;
						haveReplacement = true;
					}
				}
			}

			if (haveReplacement) {
				out = replacement.c_str();
			}
		}
	}

	bool IsInstalled() {
		return installed.load(std::memory_order_acquire);
	}

	void Install() {
		std::call_once(installOnce, [](){
			REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(14399, 14552) };

			//Detours differs from MinHook here: originalFn must already point at the TARGET
			//before DetourAttach. On a successful commit Detours rewrites it to point at the
			//trampoline it built, so afterwards calling originalFn runs the displaced
			//instructions and continues into the real function.
			originalFn = reinterpret_cast<GetDescription_t>(target.address());

			if (DetourTransactionBegin() != NO_ERROR) {
				logger::error("DetourTransactionBegin failed");
				originalFn = nullptr;
				return;
			}

			//Detours fixes up the instruction pointer of the threads you enumerate. We
			//install at kDataLoaded, before anything has queried a description, so the
			//main thread is the only one that could be inside the target.
			if (DetourUpdateThread(GetCurrentThread()) != NO_ERROR) {
				logger::error("DetourUpdateThread failed");
				DetourTransactionAbort();
				originalFn = nullptr;
				return;
			}

			LONG error = DetourAttach(
				reinterpret_cast<PVOID*>(&originalFn),
				reinterpret_cast<PVOID>(&DetourGetDescription));

			if (error != NO_ERROR) {
				logger::error("DetourAttach failed for TESDescription::GetDescription, error[{}]", error);
				DetourTransactionAbort();
				originalFn = nullptr;
				return;
			}

			error = DetourTransactionCommit();
			if (error != NO_ERROR) {
				logger::error("DetourTransactionCommit failed, error[{}]", error);
				originalFn = nullptr;
				return;
			}

			installed.store(true, std::memory_order_release);
			logger::info("TESDescription::GetDescription hooked at [{:X}]", target.address());
		});
	}

	bool SetOverride(RE::TESForm* akForm, std::string desc) {
		if (!IsInstalled()) {
			logger::error("Description hook is not installed, cannot set a description. Set bHookFormDescriptionEnabled to 1 in Data/Skse/Plugins/DbSkseFunctions.ini");
			return false;
		}

		if (!gfuncs::IsFormValid(akForm)) {
			return false;
		}

		auto* description = akForm->As<RE::TESDescription>();
		if (!description) {
			logger::debug("no TESDescription component on [{}]", gfuncs::GetFormNameAndId(akForm));
			return false;
		}

		const RE::FormID formId = akForm->GetFormID();

		{
			std::unique_lock lock(descMutex);
			descOwners[description] = formId;
			descOverrides[formId]   = std::move(desc);
		}

		hasAnyOverride.store(true, std::memory_order_release);
		return true;
	}

	bool ClearOverride(RE::TESForm* akForm) {
		if (!gfuncs::IsFormValid(akForm)) {
			return false;
		}

		const RE::FormID formId = akForm->GetFormID();

		bool erased = false;
		{
			std::unique_lock lock(descMutex);

			erased = (descOverrides.erase(formId) > 0);

			if (auto* description = akForm->As<RE::TESDescription>()) {
				descOwners.erase(description);
			}

			if (descOverrides.empty()) {
				hasAnyOverride.store(false, std::memory_order_release);
			}
		}

		return erased;
	}

	void ClearOverrideById(RE::FormID formId) {
		std::unique_lock lock(descMutex);

		descOverrides.erase(formId);

		//the form may already be destroyed, so sweep descOwners by value rather than
		//looking the component up again
		for (auto it = descOwners.begin(); it != descOwners.end(); ) {
			it = (it->second == formId) ? descOwners.erase(it) : std::next(it);
		}

		if (descOverrides.empty()) {
			hasAnyOverride.store(false, std::memory_order_release);
		}
	}

	std::string GetOverride(RE::TESForm* akForm) {
		if (!gfuncs::IsFormValid(akForm)) {
			return "";
		}

		std::shared_lock lock(descMutex);

		auto it = descOverrides.find(akForm->GetFormID());
		return (it != descOverrides.end()) ? it->second : "";
	}
} 

bool SetFormDescription(RE::StaticFunctionTag*, RE::TESForm* akForm, std::string desc) {
	logger::trace("desc[{}]", desc);
	return descriptionHook::SetOverride(akForm, std::move(desc));
}

std::string GetDescription(RE::TESForm* akForm, std::string newLineReplacer) {
    if (!gfuncs::IsFormValid(akForm)) {
        logger::warn("akForm doesn't exist or isn't valid");
        return "";
    }

    RE::BSString descriptionString;
    std::string s = "";
    auto description = akForm->As<RE::TESDescription>();

    if (description == NULL) {
        logger::warn("couldn't cast form[{}] ID[{}] as description", gfuncs::GetFormName(akForm), akForm->GetFormID());
        // return "";
    }
    else {
        description->GetDescription(descriptionString, nullptr);
        s = static_cast<std::string>(descriptionString);
    }

    if (s == "") {
        RE::MagicItem* magicItem = akForm->As<RE::MagicItem>();
        s = GetMagicItemDescription(magicItem);
    }

    if (s == "") {
        RE::TESEnchantableForm* enchantForm = akForm->As<RE::TESEnchantableForm>();
        if (enchantForm) {
            RE::EnchantmentItem* enchantment = enchantForm->formEnchanting;
            if (gfuncs::IsFormValid(enchantment)) {
                RE::MagicItem* magicItem = enchantment->As<RE::MagicItem>();
                if (gfuncs::IsFormValid(magicItem)) {
                    s = GetMagicItemDescription(magicItem);
                }
            }
        }
    }

    if (newLineReplacer != "") {
        gfuncs::String_ReplaceAll(s, "\r", newLineReplacer);
        gfuncs::String_ReplaceAll(s, "\n", newLineReplacer);
    }
    return s;
}

std::string GetFormDescription(RE::StaticFunctionTag*, RE::TESForm* akForm, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer, int noneStringType, std::string nullFormString) {
    if (!gfuncs::IsFormValid(akForm)) {
        return nullFormString;
    }

    std::string s = GetDescription(akForm, newLineReplacer);

    if (s == "") {
        if (noneStringType == 2) {
            if (gfuncs::IsFormValid(akForm)) {
                s = gfuncs::IntToHex(akForm->GetFormID());
            }
        }
        else if (noneStringType == 1) {
            if (gfuncs::IsFormValid(akForm)) {
                s = GetFormEditorId(nullptr, akForm, "");
            }
        }
    }
    else if (maxCharacters > 0) {
        if (s.size() > maxCharacters) {
            s = s.substr(0, maxCharacters) + overMaxCharacterSuffix;
        }
    }
    return s;
}

std::vector<RE::BSFixedString> GetFormDescriptions(RE::StaticFunctionTag*, std::vector<RE::TESForm*> akForms, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer, int noneStringType, std::string nullFormString) {
    std::vector<RE::BSFixedString> descriptions;
    if (akForms.size() == 0) {
        logger::warn("akForms is size 0");
        return descriptions;
    }

    if (sortOption >= 3 && sortOption <= 8) {
        sortOption -= 2; // 1 & 2 sorts by description, else sort by name, editorID, or formID, which are between 1 and 6 in SortFormArray function.
        std::vector<RE::TESForm*> sortedForms = SortFormArray(nullptr, akForms, sortOption);
        std::vector<std::string> sDescriptions = GetFormDescriptionsAsStrings(sortedForms, 0, maxCharacters, overMaxCharacterSuffix, newLineReplacer, noneStringType, nullFormString);
        std::copy(sDescriptions.begin(), sDescriptions.end(), std::back_inserter(descriptions));
    }
    else {
        std::vector<std::string> sDescriptions = GetFormDescriptionsAsStrings(akForms, sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer, noneStringType, nullFormString);
        std::copy(sDescriptions.begin(), sDescriptions.end(), std::back_inserter(descriptions));
    }

    return descriptions;
}

std::vector<RE::BSFixedString> GetFormDescriptionsFromList(RE::StaticFunctionTag*, RE::BGSListForm* akFormlist, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer, int noneStringType, std::string nullFormString) {
    std::vector<RE::BSFixedString> descriptions;
    if (!akFormlist) {
        logger::warn("akFormlist doesn't exist");
        return descriptions;
    }

    if (sortOption >= 3 && sortOption <= 8) {
        sortOption -= 2; // 1 & 2 sorts by description, else sort by name, editorID, or formID, which are between 1 and 6 in SortFormArray function.
        std::vector<RE::TESForm*> sortedForms = FormListToArray(nullptr, akFormlist, sortOption);
        std::vector<std::string> sDescriptions = GetFormDescriptionsAsStrings(sortedForms, 0, maxCharacters, overMaxCharacterSuffix, newLineReplacer, noneStringType, nullFormString);
        std::copy(sDescriptions.begin(), sDescriptions.end(), std::back_inserter(descriptions));
    }
    else {
        std::vector<std::string> sDescriptions = GetFormDescriptionsAsStrings(akFormlist, sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer, noneStringType, nullFormString);
        std::copy(sDescriptions.begin(), sDescriptions.end(), std::back_inserter(descriptions));
    }

    return descriptions;
}

std::vector<RE::BSFixedString> GetFormNames(RE::StaticFunctionTag*, std::vector<RE::TESForm*> akForms, int sortOption, int noneStringType, std::string nullFormString) {
    std::vector<RE::BSFixedString> formNames;
    if (akForms.size() == 0) {
        logger::warn("akForms is size 0");
        return formNames;
    }

    std::vector<std::string> sFormNames = GetFormNamesAsStrings(akForms, sortOption, noneStringType, nullFormString);
    std::copy(sFormNames.begin(), sFormNames.end(), std::back_inserter(formNames));

    return formNames;
}

std::vector<RE::BSFixedString> GetFormNamesFromList(RE::StaticFunctionTag*, RE::BGSListForm* akFormlist, int sortOption, int noneStringType, std::string nullFormString) {
    std::vector<RE::BSFixedString> formNames;
    if (!akFormlist) {
        logger::warn("akFormlist doesn't exist");
        return formNames;
    }

    std::vector<std::string> sFormNames = GetFormNamesAsStrings(akFormlist, sortOption, noneStringType, nullFormString);
    std::copy(sFormNames.begin(), sFormNames.end(), std::back_inserter(formNames));

    return formNames;
}

std::vector<RE::BSFixedString> GetLoadedModNames(RE::StaticFunctionTag*, int sortOption) {
    std::vector<RE::BSFixedString> fileNames;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedModCount();

        if (sortOption == 1 || sortOption == 2) {
            std::vector<std::string> sfileNames = GetLoadedModNamesAsStrings(sortOption);
            std::copy(sfileNames.begin(), sfileNames.end(), std::back_inserter(fileNames));
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedModByIndex(i);
                if (file) {
                    fileNames.push_back(file->GetFilename());
                }
            }
        }
    }
    return fileNames;
}

std::vector<RE::BSFixedString> GetLoadedLightModNames(RE::StaticFunctionTag*, int sortOption) {
    std::vector<RE::BSFixedString> fileNames;
	auto* dataHandler = RE::TESDataHandler::GetSingleton();
    if (dataHandler) {
        int modCount = dataHandler->GetLoadedLightModCount();

        if (sortOption == 1 || sortOption == 2) {
            std::vector<std::string> sfileNames = GetLoadedLightModNamesAsStrings(sortOption);
            std::copy(sfileNames.begin(), sfileNames.end(), std::back_inserter(fileNames));
        }
        else {
            for (int i = 0; i < modCount; i++) {
                auto* file = dataHandler->LookupLoadedLightModByIndex(i);
                if (file) {
                    fileNames.push_back(file->GetFilename());
                }
            }
        }
    }
    return fileNames;
}

std::vector<RE::BSFixedString> GetAllLoadedModNames(RE::StaticFunctionTag*, int sortOption) {
    std::vector<RE::BSFixedString> fileNames;

    if (sortOption == 1 || sortOption == 2) {
        std::vector<std::string> sfileNames = GetLoadedModNamesAsStrings(0);
        std::vector<std::string> slightfileNames = GetLoadedLightModNamesAsStrings(0);
        sfileNames.reserve(sfileNames.size() + slightfileNames.size());
        sfileNames.insert(sfileNames.end(), slightfileNames.begin(), slightfileNames.end());
        std::sort(sfileNames.begin(), sfileNames.end());
        if (sortOption == 2) {
            std::reverse(sfileNames.begin(), sfileNames.end());
        }
        std::copy(sfileNames.begin(), sfileNames.end(), std::back_inserter(fileNames));
    }
    else {
        fileNames = GetLoadedModNames(nullptr, sortOption);
        std::vector<RE::BSFixedString> lightFileNames = GetLoadedLightModNames(nullptr, sortOption);
        fileNames.reserve(fileNames.size() + lightFileNames.size());
        fileNames.insert(fileNames.end(), lightFileNames.begin(), lightFileNames.end());
    }

    return fileNames;
}

std::vector<RE::BSFixedString> GetLoadedModDescriptions(RE::StaticFunctionTag*, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<RE::BSFixedString> fileDescriptions;

    if (sortOption == 3 || sortOption == 4) {
        std::vector<std::string> sfileNamesAndDescriptions = GetLoadedModNamesAndDescriptionsAsStrings(sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer);
        for (int i = 0; i < sfileNamesAndDescriptions.size(); i++) {
            std::size_t delimIndex = sfileNamesAndDescriptions[i].find("||");
            if (delimIndex != std::string::npos) {
                delimIndex += 2;
                fileDescriptions.push_back(sfileNamesAndDescriptions[i].substr(delimIndex));
            }
        }
    }
    else {
        std::vector<std::string> sfileDescriptions = GetLoadedModDescriptionsAsStrings(sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer);
        std::copy(sfileDescriptions.begin(), sfileDescriptions.end(), std::back_inserter(fileDescriptions));
    }
    return fileDescriptions;
}

std::vector<RE::BSFixedString> GetLoadedLightModDescriptions(RE::StaticFunctionTag*, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<RE::BSFixedString> fileDescriptions;

    if (sortOption == 3 || sortOption == 4) {
        std::vector<std::string> sfileNamesAndDescriptions = GetLoadedLightModNamesAndDescriptionsAsStrings(sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer);
        for (int i = 0; i < sfileNamesAndDescriptions.size(); i++) {
            std::size_t delimIndex = sfileNamesAndDescriptions[i].find("||");
            if (delimIndex != std::string::npos) {
                delimIndex += 2;
                fileDescriptions.push_back(sfileNamesAndDescriptions[i].substr(delimIndex));
            }
        }
    }
    else {
        std::vector<std::string> sfileDescriptions = GetLoadedLightModDescriptionsAsStrings(sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer);
        std::copy(sfileDescriptions.begin(), sfileDescriptions.end(), std::back_inserter(fileDescriptions));
    }
    return fileDescriptions;
}

std::vector<RE::BSFixedString> GetAllLoadedModDescriptions(RE::StaticFunctionTag*, int sortOption, int maxCharacters, std::string overMaxCharacterSuffix, std::string newLineReplacer) {
    std::vector<RE::BSFixedString> fileDescriptions;

    if (sortOption == 3 || sortOption == 4) {
        std::vector<std::string> sfileNamesAndDescriptions = GetAllLoadedModNamesAndDescriptionsAsStrings(sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer);
        for (int i = 0; i < sfileNamesAndDescriptions.size(); i++) {
            auto delimIndex = sfileNamesAndDescriptions[i].find("||");
            if (delimIndex != std::string::npos) {
                delimIndex += 2;
                fileDescriptions.push_back(sfileNamesAndDescriptions[i].substr(delimIndex));
            }
        }
    }
    else {
        std::vector<std::string> sfileDescriptions = GetAllLoadedModDescriptionsAsStrings(sortOption, maxCharacters, overMaxCharacterSuffix, newLineReplacer);
        std::copy(sfileDescriptions.begin(), sfileDescriptions.end(), std::back_inserter(fileDescriptions));
    }
    return fileDescriptions;
}

bool FormNameMatches(RE::TESForm* akForm, std::string& sFormName, bool checkIdentity) {
    bool nameMatches = false;
    if (gfuncs::IsFormValid(akForm, false, checkIdentity)) {
        auto* ref = akForm->AsReference();
        if (gfuncs::IsFormValid(ref)) {
            nameMatches = (gfuncs::SafeString(ref->GetDisplayFullName()) == sFormName);
            if (!nameMatches) {
                RE::TESForm* baseForm = ref->GetBaseObject();
                if (gfuncs::IsFormValid(baseForm)) {
                    nameMatches = (baseForm->GetName() == sFormName);
                }
            }
        }
        else {
            nameMatches = (akForm->GetName() == sFormName);
        }
    }
    return nameMatches;
}

bool FormNameContains(RE::TESForm* akForm, std::string& sFormName, bool checkIdentity) {
    std::string akFormName = "";
    bool akFormNameContainsSFormName = false;
    if (gfuncs::IsFormValid(akForm, false, checkIdentity)) {
        auto* ref = akForm->AsReference();
        if (gfuncs::IsFormValid(ref)) {
            akFormName = gfuncs::SafeString(ref->GetDisplayFullName());
            if (akFormName != "") {
                akFormNameContainsSFormName = (akFormName.find(sFormName) != std::string::npos);
            }
            if (!akFormNameContainsSFormName) {
                RE::TESForm* baseForm = ref->GetBaseObject();
                if (gfuncs::IsFormValid(baseForm)) {
                    akFormName = baseForm->GetName();
                    akFormNameContainsSFormName = (akFormName.find(sFormName) != std::string::npos);
                }
            }
        }
        else {
            akFormName = akForm->GetName();
            akFormNameContainsSFormName = (akFormName.find(sFormName) != std::string::npos);
        }
    }
    return akFormNameContainsSFormName;
}

//send mod event ===========================================================================================================================
enum class FunctionArgType { kBool, kInt, kFloat, kString, kForm };

struct FunctionArg {
	FunctionArgType type = FunctionArgType::kString;
	bool b = false;
	std::int32_t i = 0;
	float f = 0.0f;
	std::string s = "";
	RE::TESForm* form = nullptr;
};

// Arguments whose count and types are set at runtime.
class DynamicFunctionArguments : public RE::BSScript::IFunctionArguments {
public:
	std::vector<FunctionArg> args;

	bool operator()(RE::BSScrapArray<RE::BSScript::Variable>& dst) const override {
		dst.resize(static_cast<std::uint32_t>(args.size()));
		for (std::size_t n = 0; n < args.size(); n++) {
			auto& arg = args[n];
			auto& var = dst[static_cast<std::uint32_t>(n)];
			switch (arg.type) {
			case FunctionArgType::kBool:
				var.SetBool(arg.b);
				break;
			case FunctionArgType::kInt:
				var.SetSInt(arg.i);
				break;
			case FunctionArgType::kFloat:
				var.SetFloat(arg.f);
				break;
			case FunctionArgType::kForm:
				if (arg.form) {
					var.Pack(arg.form);
				} else {
					var.SetNone();
				}
				break;
			default:
				var.SetString(arg.s);
				break;
			}
		}
		return true;
	}
};

// "0x14" = hex, "20" or "-123" = decimal (what Papyrus gives for "id:" + form.GetFormID()).
// "0x800|MyMod.esp" = local form id in that plugin.
RE::TESForm* ParseForm(const std::string& value) {
	std::string idString = value;
	std::string plugin;
	auto separator = value.find('|');
	if (separator != std::string::npos) {
		idString = value.substr(0, separator);
		plugin = value.substr(separator + 1);
	}

	std::int64_t id = 0;
	try {
		if (idString.size() > 2 && idString[0] == '0' && (idString[1] == 'x' || idString[1] == 'X')) {
			id = static_cast<std::int64_t>(std::stoull(idString.substr(2), nullptr, 16));
		} else {
			id = std::stoll(idString, nullptr, 10);
		}
	} catch (...) {
		logger::warn("SendModEvent: [{}] isn't a valid form id", value);
		return nullptr;
	}

	RE::TESForm* akForm = nullptr;
	auto formId = static_cast<RE::FormID>(static_cast<std::uint32_t>(id));
	if (!plugin.empty()) {
		auto* dataHandler = RE::TESDataHandler::GetSingleton();
		akForm = dataHandler ? dataHandler->LookupForm(formId, plugin) : nullptr;
	}
	akForm = RE::TESForm::LookupByID(formId);
	return gfuncs::IsFormValid(akForm, false, false) ? akForm : nullptr;
}

FunctionArg ParseFunctionArg(const std::string& element) {
	FunctionArg arg;
	auto colonIndex = element.find(':');
	std::string prefix = colonIndex != std::string::npos ? gfuncs::ToLowerCase(element.substr(0, colonIndex)) : "";
	std::string value = colonIndex != std::string::npos ? element.substr(colonIndex + 1) : element;

	try {
		if (prefix == "b") {
			arg.type = FunctionArgType::kBool;
			arg.b = gfuncs::StringToBool(value);
			return arg;
		}
		if (prefix == "i") {
			arg.type = FunctionArgType::kInt;
			arg.i = gfuncs::ParseNumber<int>(value).value_or(0);
			return arg;
		}
		if (prefix == "f") {
			arg.type = FunctionArgType::kFloat;
			arg.f = gfuncs::ParseNumber<float>(value).value_or(0.0f);
			return arg;
		}
		if (prefix == "id") {
			arg.type = FunctionArgType::kForm;
			arg.form = ParseForm(value);
			return arg;
		}
		if (prefix == "s"){
			arg.type = FunctionArgType::kString;
			arg.s = value;
		}
	} catch (...) {
		logger::warn("SendModEvent: couldn't read [{}], sending it as a string", element);
		arg = FunctionArg();
		arg.s = element;
		return arg;
	}

	// "s:" or no known prefix = string. With no known prefix the whole element is sent, colon included.
	arg.type = FunctionArgType::kString;
	arg.s = (prefix == "s") ? value : element;
	return arg;
}

bool SendModEvent(RE::StaticFunctionTag*, std::string eventName, std::vector<std::string> eventArgs) {
	auto* bssVm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
	if (!bssVm || eventName.empty()) {
		return false;
	}

	// the VM deletes the arguments after the event is sent, the same as with MakeFunctionArguments
	auto* args = new DynamicFunctionArguments();
	args->args.reserve(eventArgs.size());
	for (auto& element : eventArgs) {
		args->args.push_back(ParseFunctionArg(element));
	}

	bssVm->SendEventAll(eventName, args);
	return true;
}
//========================================================================================================================================================

namespace Utility {
	bool BindPapyrusFunctions(RE::BSScript::IVirtualMachine* vm) {
        logger::trace("Binding Utility Papyrus Functions");

        vm->RegisterFunction("GetAllScriptsAttachedToAlias", "DbSkseFunctions", GetAllScriptsAttachedToAlias);
        vm->RegisterFunction("GetAllScriptsAttachedToForm", "DbSkseFunctions", GetAllScriptsAttachedToForm);
        vm->RegisterFunction("GetScriptHierarchyOnForm", "DbSkseFunctions", GetScriptHierarchyOnForm);
        vm->RegisterFunction("ScriptHasParentOnForm", "DbSkseFunctions", ScriptHasParentOnForm);
        vm->RegisterFunction("ScriptHasChildOnForm", "DbSkseFunctions", ScriptHasChildOnForm);
        vm->RegisterFunction("IsScriptAttachedToForm", "DbSkseFunctions", IsScriptAttachedToForm);
        vm->RegisterFunction("GetScriptHierarchyOnAlias", "DbSkseFunctions", GetScriptHierarchyOnAlias);
        vm->RegisterFunction("ScriptHasParentOnAlias", "DbSkseFunctions", ScriptHasParentOnAlias);
        vm->RegisterFunction("ScriptHasChildOnAlias", "DbSkseFunctions", ScriptHasChildOnAlias);
        vm->RegisterFunction("IsScriptAttachedToAlias", "DbSkseFunctions", IsScriptAttachedToAlias);
        vm->RegisterFunction("AttachObjectReferenceScriptToBaseForm", "DbSkseFunctions", AttachObjectReferenceScriptToBaseForm);
        vm->RegisterFunction("StopAttachingObjectReferenceScriptsToNewRefs", "DbSkseFunctions", StopAttachingObjectReferenceScriptsToNewRefs);
        vm->RegisterFunction("AttachScriptToForm", "DbSkseFunctions", AttachScriptToForm);
        vm->RegisterFunction("AttachScriptToAlias", "DbSkseFunctions", AttachScriptToAlias);
        vm->RegisterFunction("GetThisScriptName", "DbSkseFunctions", GetThisScriptName);
        vm->RegisterFunction("GetThisFunctionName", "DbSkseFunctions", GetThisFunctionName);
        vm->RegisterFunction("GetClipBoardText", "DbSkseFunctions", GetClipBoardText);
        vm->RegisterFunction("SetClipBoardText", "DbSkseFunctions", SetClipBoardText);
        vm->RegisterFunction("IsWhiteSpace", "DbSkseFunctions", IsWhiteSpace);
        vm->RegisterFunction("CountWhiteSpaces", "DbSkseFunctions", CountWhiteSpaces);
        vm->RegisterFunction("RemoveWhiteSpaces", "DbSkseFunctions", RemoveWhiteSpaces);
        vm->RegisterFunction("StringReplace", "DbSkseFunctions", StringReplace);
        vm->RegisterFunction("StringReplaceInArray", "DbSkseFunctions", StringReplaceInArray);
        vm->RegisterFunction("SortStringArray", "DbSkseFunctions", SortStringArray);
        vm->RegisterFunction("JoinStrings", "DbSkseFunctions", JoinStrings);
        vm->RegisterFunction("JoinStringsClamped", "DbSkseFunctions", JoinStringsClamped);
        vm->RegisterFunction("AddStringBeforeCapsInString", "DbSkseFunctions", AddStringBeforeCapsInString);
        vm->RegisterFunction("CombineStringElements", "DbSkseFunctions", CombineStringElements);
        vm->RegisterFunction("GetStringIndexes", "DbSkseFunctions", GetStringIndexes); 
        vm->RegisterFunction("GetStringsThatContain", "DbSkseFunctions", GetStringsThatContain); 
        vm->RegisterFunction("GetMappedStrings", "DbSkseFunctions", GetMappedStrings); 
        vm->RegisterFunction("FindInStringArray", "DbSkseFunctions", FindInStringArray); 
        vm->RegisterFunction("ConvertNumberStringToEnglishText", "DbSkseFunctions", ConvertNumberStringToEnglishText); 
        vm->RegisterFunction("ConvertEnglishTextToInt", "DbSkseFunctions", ConvertEnglishTextToInt); 
        vm->RegisterFunction("ConvertEnglishTextToFloat", "DbSkseFunctions", ConvertEnglishTextToFloat); 
        vm->RegisterFunction("CreateSequentialStringArray", "DbSkseFunctions", CreateSequentialStringArray); 
        vm->RegisterFunction("CreateSequentialIntArray", "DbSkseFunctions", CreateSequentialIntArray); 
        vm->RegisterFunction("CreateSequentialFloatArray", "DbSkseFunctions", CreateSequentialFloatArray); 
		
        vm->RegisterFunction("ModHasFormType", "DbSkseFunctions", ModHasFormType);
        vm->RegisterFunction("SetFormDescription", "DbSkseFunctions", SetFormDescription);
        vm->RegisterFunction("GetFormDescription", "DbSkseFunctions", GetFormDescription);
        vm->RegisterFunction("GetFormDescriptions", "DbSkseFunctions", GetFormDescriptions);
        vm->RegisterFunction("GetFormDescriptionsFromList", "DbSkseFunctions", GetFormDescriptionsFromList);
        vm->RegisterFunction("GetFormNames", "DbSkseFunctions", GetFormNames);
        vm->RegisterFunction("GetFormNamesFromList", "DbSkseFunctions", GetFormNamesFromList);
        vm->RegisterFunction("GetFormEditorId", "DbSkseFunctions", GetFormEditorId);
        vm->RegisterFunction("GetFormEditorIds", "DbSkseFunctions", GetFormEditorIds);
        vm->RegisterFunction("GetFormEditorIdsFromList", "DbSkseFunctions", GetFormEditorIdsFromList);
        vm->RegisterFunction("GetLoadedModNames", "DbSkseFunctions", GetLoadedModNames);
        vm->RegisterFunction("GetLoadedLightModNames", "DbSkseFunctions", GetLoadedLightModNames);
        vm->RegisterFunction("GetAllLoadedModNames", "DbSkseFunctions", GetAllLoadedModNames);
        vm->RegisterFunction("GetLoadedModDescriptions", "DbSkseFunctions", GetLoadedModDescriptions);
        vm->RegisterFunction("GetLoadedLightModDescriptions", "DbSkseFunctions", GetLoadedLightModDescriptions);
        vm->RegisterFunction("GetAllLoadedModDescriptions", "DbSkseFunctions", GetAllLoadedModDescriptions);
        vm->RegisterFunction("SortFormArray", "DbSkseFunctions", SortFormArray);
        vm->RegisterFunction("FormListToArray", "DbSkseFunctions", FormListToArray);
        vm->RegisterFunction("AddFormsToList", "DbSkseFunctions", AddFormsToList);
        vm->RegisterFunction("GetGameHoursPassed", "DbSkseFunctions", GetGameHoursPassed);
        vm->RegisterFunction("GameHoursToRealTimeSeconds", "DbSkseFunctions", GameHoursToRealTimeSeconds);
        vm->RegisterFunction("IsGamePaused", "DbSkseFunctions", IsGamePaused);
        vm->RegisterFunction("IsInMenu", "DbSkseFunctions", IsInMenu);
        vm->RegisterFunction("IsLocalMapMenuOpen", "DbSkseFunctions", IsLocalMapMenuOpen);
        vm->RegisterFunction("GetLastMenuOpened", "DbSkseFunctions", GetLastMenuOpened);
        vm->RegisterFunction("GetAllMenusOpened", "DbSkseFunctions", GetAllMenusOpened);
        vm->RegisterFunction("RefreshItemMenu", "DbSkseFunctions", RefreshItemMenu);
        vm->RegisterFunction("RefreshMapMenu", "DbSkseFunctions", RefreshMapMenu);
        vm->RegisterFunction("LoadMostRecentSaveGame", "DbSkseFunctions", LoadMostRecentSaveGame);
        vm->RegisterFunction("SendModEvent", "DbSkseFunctions", SendModEvent);

        return true;
    }
}
