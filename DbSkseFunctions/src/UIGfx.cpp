#include "UIGfx.h"
#include "GeneralFunctions.h"
#include "RE/B/BSCoreTypes.h"
#include "RE/B/BookMenu.h"
#include "RE/F/FunctionArguments.h"
#include "RE/G/GFxValue.h"
#include "RE/G/GMatrix2D.h"
#include "RE/G/GRenderer.h"
#include "RE/T/TypeTraits.h"
#include "SKSE/Logger.h"
#include "SharedVariables.h"
#include <algorithm>
#include <mutex>
#include <string.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <winbase.h>
#include <zlib.h>

namespace gfx {
	bool IsMenuOpen(std::string menuName){
		if (menuName.empty()){
			return false;
		}
		
		auto* ui = RE::UI::GetSingleton();
		if (!ui){
			return false;
		}
		
		if (gfuncs::ToLowerCase(menuName) == "book"){
			return ui->IsMenuOpen(RE::BookMenu::MENU_NAME);
		}
		
		return ui->IsMenuOpen(menuName);
	}
	
    std::string GetGFxTypeString(int type) {
        switch (type) {
            case 0: { return "Undefined"; }
            case 1: { return "Null"; }
            case 2: { return "Bool"; }
            case 3: { return "Number"; }
            case 4: { return "String"; }
            case 5: { return "StringW"; }
            case 6: { return "Object"; }
            case 7: { return "Array"; }
            case 8: { return "DisplayObject"; }
        }
        return ("unrecognize type [" + std::to_string(type) + "]");
    }
	
    std::string GetGfxValueAsString(const RE::GFxValue& gfxValue) {
		if (gfxValue.IsString()) {
			return gfxValue.GetString();
		}
		if (gfxValue.IsStringW()) {
			std::wstring ws(gfxValue.GetStringW());
			return std::string(ws.begin(), ws.end());
		}
		if (gfxValue.IsNumber()) {
			return std::to_string(gfxValue.GetNumber());
		}
		if (gfxValue.IsBool()) {
			return gfuncs::BoolToString(gfxValue.GetBool());   // true / false
		}
		if (gfxValue.IsArray()) {
			//every index gets an entry so positions match GetArraySize()
			std::vector<std::string> elements;
			elements.reserve(gfxValue.GetArraySize());

			for (std::uint32_t i = 0; i < gfxValue.GetArraySize(); i++) {
				RE::GFxValue element;
				if (!gfxValue.GetElement(i, &element)) {
					elements.emplace_back("x:"); //"x:" means set null 
				}
				else if (element.IsUndefined() || element.IsNull()){
					elements.emplace_back("x:"); //"x:" means set null 
				}
				else if (element.IsObject() || element.IsDisplayObject()) {
					elements.emplace_back("o:"); //"o:" means keep object as is
				}
				else if (element.IsArray()) {
					elements.emplace_back("a:[o:]:a"); //nested arrays not supported, "a:[o:]:a" means keep array as is
				}
				else {
					std::string s = GetGfxValueAsString(element);
					elements.push_back(s.empty() ? "s:" : std::move(s));   //"s:" parses back to an empty string
				}
			}
			return "a:[" + gfuncs::JoinStrings(elements, "||") + "]:a";
		}
		return "";
	}

	std::string GetGfxValueAsString(RE::GFxValue& gfxValue) {
		return GetGfxValueAsString(static_cast<const RE::GFxValue&>(gfxValue));
	}
	
    std::string GetItemListPathForItemMenu(std::string_view menuName) {
        if (menuName == RE::CraftingMenu::MENU_NAME) {
            return "_root.Menu.InventoryLists.panelContainer.itemList";
        }
        else if (menuName == RE::FavoritesMenu::MENU_NAME) {
            return "_root.MenuHolder.Menu_mc.itemList";
        }
        else {
            //for these menus :
           //"inventorymenu"
           //"bartermenu"
           //"containermenu"
           //"giftmenu"
           //"magicmenu"
            return "_root.Menu_mc.inventoryLists.itemList";
        }
    }

    void InvokeInt(std::string_view menuPath, std::string target, int arg) {
		auto* bssVm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		
        if (bssVm) {
            auto* args = RE::MakeFunctionArguments((std::string)menuPath, (std::string)target, (int)arg);
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
            result.reset();
            bssVm->DispatchStaticCall("UI", "InvokeInt", args, result);
            delete args;
        }
    }

    void SetItemMenuSelection(std::string_view menuPath, int index) {
        //std::string path = (gfx::GetItemListPathForItemMenu(menuPath) + ".ItemsListEntry" + std::to_string(topDownIndex) + ".this._parent.onItemRollOver");
        std::string path = (gfx::GetItemListPathForItemMenu(menuPath) + ".onItemRollOver");
        
        InvokeInt(menuPath, path, index);
    }

    bool IsGfxMemberValid(const RE::GFxValue& gfxValue, std::string gfxName) {
        if (gfxValue == NULL) {
            //logger::error("gfxValue [{}] is NULL", gfxName);
            return false;
        }
        else if (gfxValue.IsNull()) {
            //logger::error("gfxValue [{}] is IsNull", gfxName);
            return false;
        }
        else if (gfxValue.IsUndefined()) {
            //logger::error("gfxValue [{}] is IsUndefined", gfxName);
            return false;
        }
        return true;
    }

    bool IsGfxMemberValid(RE::GFxValue& gfxValue, std::string gfxName) {
        if (gfxValue == NULL) {
            //logger::error("gfxValue [{}] is NULL", gfxName);
            return false;
        }
        else if (gfxValue.IsNull()) {
            //logger::error("gfxValue [{}] is IsNull", gfxName);
            return false;
        }
        else if (gfxValue.IsUndefined()) {
            //logger::error("gfxValue [{}] is IsUndefined", gfxName);
            return false;
        }
        return true;
    }

    bool CanGfxValueVisitMembers(RE::GFxValue& gfxValue) {
        if (gfxValue == NULL) {
            return false;
        }
        int gfxtype = static_cast<int>(gfxValue.GetType());
        //type is bool, number, string or stringW
        if (gfxtype >= 2 && gfxtype <= 5) {
            return false;
        }
        return true;
    }

    bool CanGfxValueVisitMembers(const RE::GFxValue& gfxValue) {
        if (gfxValue == NULL) {
            return false;
        }
        int gfxtype = static_cast<int>(gfxValue.GetType());
        //type is bool, number, string or stringW
        if (gfxtype >= 2 && gfxtype <= 5) {
            return false;
        }
        return true;
    }

    bool GFxMemberNameIsValid(std::string name) {
        if (name.find("constraints") != std::string::npos) {
            return false;
        }
        if (name.find("scope") != std::string::npos) {
            return false;
        }
        if (name.find("track") != std::string::npos) {
            return false;
        }
        if (name.find("focusTarget") != std::string::npos) {
            return false;
        }

        if (gfuncs::StringHasNCharacters(name, '.', 10)) {
            return false;
        }

        std::string::difference_type n = std::count(name.begin(), name.end(), '.');

        // optional: convert to int
        int count = static_cast<int>(n);

        return true;
    }

    std::vector<std::pair<const char*, RE::GFxValue>> GetGFxMembers(const RE::GFxValue& gfxValue) {
        std::vector<std::pair<const char*, RE::GFxValue>> members;

        int gfxtype = static_cast<int>(gfxValue.GetType());
        if (CanGfxValueVisitMembers(gfxValue)) {
            gfxValue.VisitMembers([&]([[maybe_unused]] const char* name, const RE::GFxValue& value) {
                std::pair<const char*, RE::GFxValue> member(name, value);
                members.push_back(member);
            });
        }
        return members;
    }

    
    void LogGFxMembers(const RE::GFxValue& gfxValue, std::string gfxName) {
        if (gfxValue == NULL) {
            logger::error("[{}] not found", gfxName);
            return;
        }

        std::string gfxValueString = GetGfxValueAsString(gfxValue);
        int gfxtype = static_cast<int>(gfxValue.GetType());
        logger::info("logging gfxValue: type[{}] valueString[{}] gfxValue[{}] ", GetGFxTypeString(gfxtype), gfxValueString, gfxName);

        //type not bool, number, string or stringW
        if (CanGfxValueVisitMembers(gfxValue)) {
            gfxValue.VisitMembers([&]([[maybe_unused]] const char* name, const RE::GFxValue& value) {
                //gfxValue.VisitMembers([&](const char* name, const RE::GFxValue& value) {
                int type = -1;
                std::string valueString = "null";
                std::string memberName = (gfxName + "." + name);

                if (value != NULL) {
                    type = static_cast<int>(value.GetType());
                    valueString = GetGfxValueAsString(value);
                }
                logger::info("type[{}] value[{}] member[{}] ", GetGFxTypeString(type), valueString, memberName);
            });
        } 
    }

    void LogGFxMembers(RE::GPtr<RE::GFxMovieView> mv, std::vector<std::string> memberStrings) {
        if (mv) {
            auto size = memberStrings.size();
            for (int i = 0; i < size; i++) {
                RE::GFxValue gfxValue;
                std::string name = memberStrings[i];
                if (mv->GetVariable(&gfxValue, name.c_str())) {
                    LogGFxMembers(gfxValue, name);
                }
                else {
                    logger::error("failed to get gfxValue for [{}]", name);
                }
                logger::info("\n\n");
            }
        }
    }

    void EraseQuantityStringFromUIitemName(std::string& uiItemName) {
        if (uiItemName != "") {
            int iStart = uiItemName.find(" (");
            if (iStart != std::string::npos) {
                int iEnd = uiItemName.find(")", iStart);
                if (iEnd != std::string::npos) {
                    int subStringStart = (iStart + 2);
                    std::string subString = uiItemName.substr(subStringStart, (iEnd - subStringStart));
                    if (gfuncs::IsDecString(subString)) {
                        uiItemName.erase(iStart, (iEnd - iStart + 1));
                    }
                }
            }
        }
    }

    //if the GFxValue has a member named "text" get its string value
    std::string GetGFxListEntryText(RE::GFxValue& listEntry) {
        std::string text = "";
        if (listEntry == NULL) {
            return text;
        }

        int gfxtype = static_cast<int>(listEntry.GetType());
        std::string sText = "text";
        //const char* cText = sText.c_str();
        //type not bool, number, string or stringW
        if (CanGfxValueVisitMembers(listEntry)) {
            listEntry.VisitMembers([&]([[maybe_unused]] const char* name, const RE::GFxValue& value) {
                //gfxValue.VisitMembers([&](const char* name, const RE::GFxValue& value) {

                std::string sName(name);
                if (sName == sText) {
                    if (value != NULL) {
                        if (value.IsString()) {
                            text = value.GetString();
                            logger::info("name[{}] text[{}]", name, text);
                        }
                    }
                }
            });
        }
        return text;
    } 

    int GetEntryDataArrayLength(std::string_view menuName, RE::GPtr<RE::GFxMovieView>mv) {
        std::string path = GetItemListPathForItemMenu(menuName) + ".listEnumeration._entryData.length";
        if (mv) {
            RE::GFxValue gfxArrayLength;
            if (mv->GetVariable(&gfxArrayLength, path.c_str())) {
                if (gfxArrayLength.IsNumber()) {
                    return  int(gfxArrayLength.GetNumber());
                }
            }
        }
        return 0;
    } 

    int GetEntryDataArrayLength(std::string_view menuName) {
		auto* ui = RE::UI::GetSingleton();
        if (ui) {
            auto mv = ui->GetMovieView(menuName);
            return GetEntryDataArrayLength(menuName, mv);
        }
        return 0;
    }

    int GetIndexForMenuItem(std::string_view menuName, std::string sItemName) {
        std::string path = GetItemListPathForItemMenu(menuName);
        //logger::trace("called");

        //sUIitemListEntryPath will be something like "_root.Menu_mc.inventoryLists.itemList.ItemsListEntry"
        //std::string sUIitemListEntryPath = path + ".listEnumeration._entryData.";
        std::string sUIitemListEntryPath = path + ".listEnumeration._entryData.";

		auto* ui = RE::UI::GetSingleton();
        if (ui) {
            auto mv = ui->GetMovieView(menuName);
            if (mv) {
                
                int i = 0;
                int iLimit = GetEntryDataArrayLength(menuName, mv);
                //std::string lString = std::format(".listEnumeration._entryData.length = {}", iLimit);
                //logger::trace("{}", lString);
                //RE::DebugNotification(lString.c_str());
                
                while (i < iLimit) {
                    std::string entryPath = (sUIitemListEntryPath + (std::to_string(i)));
                    //RE::GFxValue entrygfx;
                    std::string textPath = entryPath + ".text";
                    RE::GFxValue textgfx;
                    std::string indexPath = entryPath + ".itemIndex";
                    RE::GFxValue indexgfx;
                    std::string uiItemName = "not found";
                    int itemIndexValue = -1;

                    //if (mv->GetVariable(&entrygfx, entryPath.c_str())) {
                    //    //LogGFxMembers(entrygfx, entryPath);
                    //    uiItemName = GetGFxListEntryText(entrygfx);
                    //}

                    if (mv->GetVariable(&indexgfx, indexPath.c_str())) {
                        if (indexgfx.IsNumber()) {
                            itemIndexValue = indexgfx.GetNumber();
                        }
                    }

                    if (mv->GetVariable(&textgfx, textPath.c_str())) {
                        if (textgfx != NULL) {
                            if (textgfx.IsString()) {
                                uiItemName = textgfx.GetString();
                                if (uiItemName == sItemName) {
                                    if (itemIndexValue > -1) {
                                        //logger::trace("uiItemName[{}], itemIndex[{}] i[{}]", uiItemName, itemIndexValue, i);
                                        return itemIndexValue;
                                    }
                                }
                            }
                        }
                    }

                    //logger::trace("uiItemName[{}], itemIndex[{}] i[{}]", uiItemName, itemIndexValue, i);
                    i++;
                }
            }
        }
        return -1;
    }

    int GetSelectedEntryIndex(std::string_view menuName) {
        int iReturn = -1;
		auto* ui = RE::UI::GetSingleton();
        if (ui) {
            auto mv = ui->GetMovieView(menuName);
            if (mv) {
                std::string selectedItemIndexPath = GetItemListPathForItemMenu(menuName) + ".selectedEntry.itemIndex";
                //std::string selectedItemIndexPath = GetItemListPathForItemMenu(menuName) + ".selectedIndex";
                RE::GFxValue gfxValue;
                if (mv->GetVariable(&gfxValue, selectedItemIndexPath.c_str())) {
                    if (gfxValue.IsNumber()) {
                        iReturn = gfxValue.GetNumber();
                    }
                }
            }
        } 
        return iReturn;
    }

    std::string GetSelectedEntryText(std::string_view menuName) {
        std::string sReturn = "";
		auto* ui = RE::UI::GetSingleton();
        if (ui) {
            auto mv = ui->GetMovieView(menuName);
            if (mv) {
                std::string selectedItemIndexPath = GetItemListPathForItemMenu(menuName) + ".selectedEntry.text";
                RE::GFxValue gfxValue;
                if (mv->GetVariable(&gfxValue, selectedItemIndexPath.c_str())) {
                    if (gfxValue.IsString()) {
                        sReturn = gfxValue.GetString();
                    }
                }
            }
        }
        return sReturn;
    }

    RE::GFxValue GetSelectedEntry(std::string_view menuName) {
        RE::GFxValue selectedEntryGfx;

		auto* ui = RE::UI::GetSingleton();
        if (ui) {
            auto mv = ui->GetMovieView(menuName);
            if (mv) {
                std::string selectedItemIndexPath = GetItemListPathForItemMenu(menuName) + ".selectedEntry";
                if (mv->GetVariable(&selectedEntryGfx, selectedItemIndexPath.c_str())) {
                    //logger::trace("selected entry found");
                }
            }
        }
        return selectedEntryGfx;
    }

	RE::GPtr<RE::GFxMovieView> GetMenuMovie(std::string menuName) {
		auto* ui = RE::UI::GetSingleton();
		if (!ui) {
			return nullptr;
		}

		//"book" addresses the Book Menu's book.swf.
		if (_stricmp(menuName.c_str(), "book") == 0) {
			auto bookMenu = ui->GetMenu<RE::BookMenu>(RE::BookMenu::MENU_NAME);
			return bookMenu ? bookMenu->GetRuntimeData().book : nullptr;
		}

		auto menu = ui->GetMenu(menuName);
		if (menu) {
			return menu->uiMovie;
		}
		
		return nullptr;
	}

	std::pair<RE::GFxValue, bool> GetUITargetGfx(std::string menuName, std::string target) {
		RE::GFxValue gfx;
		RE::GPtr<RE::GFxMovieView> mv = GetMenuMovie(menuName);
		const bool got = mv ? mv->GetVariable(&gfx, target.c_str()) : false;
		return { gfx, got };
	}
	
    //papyrus functions====================================================================================================================
    int GetUiTargetType(RE::StaticFunctionTag*, std::string menuName, std::string target) {
        int gfxtype = -1;
        auto gfxp = GetUITargetGfx(menuName, target);
        if (gfxp.second == true) {
            gfxtype = static_cast<int>(gfxp.first.GetType());
        }
        return gfxtype;
    }

    std::string GetUiTargetTypeAsString(RE::StaticFunctionTag*, std::string menuName, std::string target) {
        auto gfxp = GetUITargetGfx(menuName, target);
        if (gfxp.second == true) {
            int gfxtype = static_cast<int>(gfxp.first.GetType());
            return GetGFxTypeString(gfxtype);
        }
        return "target not found";
    }

    std::string GetUiTargetValueAsString(RE::StaticFunctionTag*, std::string menuName, std::string target) {
        auto gfxp = GetUITargetGfx(menuName, target);
        if (gfxp.second == true) {
            return GetGfxValueAsString(gfxp.first);
        }
        return "";
    }
	
	//return a string if the target was found or the menuName menu is open. 
	//For the OnUITargetChanged Event to determine whether to keep polling or not.
	std::optional<std::string> GetUiTargetValueAsStringCpp(std::string menuName, std::string target) {
		std::string sReturn;
        auto gfxp = GetUITargetGfx(menuName, target);
        if (gfxp.second == true) {
			return GetGfxValueAsString(gfxp.first);
		}
		
		if (IsMenuOpen(menuName)){
			return "";
		}
		
		return std::nullopt;
	}
	
	std::string StringArrayToActionScriptArrayArg(RE::StaticFunctionTag*, std::vector<std::string> arr){
		return "a:[" + gfuncs::JoinStrings(arr, "||") + "]:a";
	}
	
	//"o:" leaves a value unchanged; "a:[o:]:a" leaves an array unchanged
	bool KeepUiArg(const std::string& s) {
		return _stricmp(s.c_str(), "o:") == 0 || _stricmp(s.c_str(), "a:[o:]:a") == 0;
	}
	
	bool IsActionScriptArrayArg(const std::string& s) {
		return (
			s.size() >= 6 &&
			_strnicmp(s.c_str(), "a:[", 3) == 0 &&
			_strnicmp(s.c_str() + s.size() - 3, "]:a", 3) == 0
		);
	}
	
	std::vector<std::string> ActionScriptArrayArgToStringArray(RE::StaticFunctionTag*, std::string asArrayArg) {
		if (!IsActionScriptArrayArg(asArrayArg)) {
			logger::warn("asArrayArg[{}] must start with a:[ and end with ]:a", asArrayArg);
			return {};
		}

		std::string s = asArrayArg.substr(3, asArrayArg.size() - 6);   //between "a:[" and "]:a"
		if (s.empty()) {
			return {};   //a:[]:a
		}
		return gfuncs::SplitString(s, "||");
	}
	
	// expects s to be something like "a:[0||true||s:false]:a"
	// setGFx false: only validate. setGFx true: fill GFxArray, creating it with mv if it isn't an array yet.
	bool SetArrayElementsFromString(const std::string& s, RE::GFxValue& GFxArray, RE::GPtr<RE::GFxMovieView> mv, bool setGFx) {
		if (!IsActionScriptArrayArg(s)) {
			return false;
		}

		if (_stricmp(s.c_str(), "a:[o:]:a") == 0) { 
			return true; //"a:[o:]:a" means keep current array as is
		}
		
		std::vector<std::string> sVec = ActionScriptArrayArgToStringArray(nullptr, s);

		if (!setGFx) {
			//validate the elements too, so a bad "n:abc" fails up front
			for (auto& str : sVec) {
				RE::GFxValue unused;
				if (!ParseUiArg(str, unused, mv, false)) {
					return false;
				}
			}
			return true;
		}

		if (!GFxArray.IsArray() && mv) {
			mv->CreateArray(&GFxArray);
		}
		
		if (!GFxArray.IsArray()) {
			return false;
		}

		GFxArray.SetArraySize(static_cast<std::uint32_t>(sVec.size()));   //0 clears it

		for (std::uint32_t i = 0; i < sVec.size(); i++) {
			if (KeepUiArg(sVec[i])) {
				//keep the existing element. New indexes past oldSize stay undefined.
				continue;
			}

			RE::GFxValue value;
			if (!ParseUiArg(sVec[i], value, mv, true)) {
				value.SetNull();
			}
			GFxArray.SetElement(i, value);   //copies, so sVec only has to live until here
		}
		return true;
	}
	
	//"true"/"false" -> bool, numeric -> number, else string.
	//Prefixes force a type: "s:" string, "n:" number, "b:" bool, "a:[" array.
	//out points into a_str for strings, so a_str must outlive the Invoke.
	bool ParseUiArg(const std::string& str, RE::GFxValue& out, RE::GPtr<RE::GFxMovieView> mv, bool setGFx) {
		auto parseNumber = [](std::string_view s, double& d) {
			auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), d);
			return ec == std::errc() && ptr == s.data() + s.size() && !s.empty();
		};
		
		if (str.size() >= 2 && str[1] == ':') {
			const std::string_view rest(str.c_str() + 2, str.size() - 2);
			switch (str[0]) {
				case 's': case 'S': {
					if (setGFx){
						out.SetString(str.c_str() + 2);
					}
					return true;
				}
				
				case 'n': case 'N': {
					double d = 0;
					if (!parseNumber(rest, d)) {
						logger::error("arg [{}] is not a valid number", str);
						return false;
					}
					if (setGFx){
						out.SetNumber(d);
					}
					return true;
				}
				
				case 'b': case 'B': {
					if (setGFx){
						out.SetBoolean(gfuncs::StringToBool(str.substr(2)));
					}
					return true;
				}
				
				case 'a': case 'A': {
					if (_strnicmp(str.c_str(), "a:[", 3) == 0) {   //"a:hello" stays a plain string
						if (!SetArrayElementsFromString(str, out, mv, setGFx)) {
							logger::error("arg [{}] is not a valid array (a:[x||y]:a)", str);
							return false;
						}
						else {
							return true;
						}
					}
					break;
				}
				
				case 'o': case 'O': {
					if (str.size() == 2) {   //exactly "o:" -> leave the value unchanged; "o:abc" stays a plain string
						return true;
					}
					break;
				}
				
				case 'x': case 'X': {
					if (str.size() == 2) {   //exactly "x:" -> null; "x:abc" stays a plain string
						if (setGFx) {
							out.SetNull();
						}
						return true;
					}
					break;
				}
			}
		}

		if (_stricmp(str.c_str(), "true") == 0) {
			if (setGFx){
				out.SetBoolean(true);
			}
			return true;
		}
		
		if (_stricmp(str.c_str(), "false") == 0) {
			if (setGFx){
				out.SetBoolean(false);
			}
			return true;
		}

		double d = 0;
		if (parseNumber(str, d)) {
			if (setGFx){
				out.SetNumber(d);
			}
			return true;
		}

		if (setGFx){
			out.SetString(str.c_str());
		}
		return true;
	}
	
	bool SetUiTargetValue(RE::StaticFunctionTag*, std::string menuName, std::string target, std::string value) {
		RE::GPtr<RE::GFxMovieView> mv = GetMenuMovie(menuName);
		if (!mv) {
			logger::warn("menu [{}] is not open", menuName);
			return false;
		}

		RE::GFxValue gfxValue;
		if (!mv->GetVariable(&gfxValue, target.c_str())) {
			return false;
		}

		if (KeepUiArg(value)) {
			return true;   //"o:" / "a:[o:]:a": leave the target unchanged
		}
		
		auto stripPrefix = [&](char c) -> std::string {
			if (value.size() >= 2 && value[1] == ':' && (value[0] == c || value[0] == std::toupper(c))) {
				return value.substr(2);
			}
			return value;
		};

		//these must outlive SetVariable: SetString/SetStringW only store the pointer
		std::string  sValue;
		std::wstring wValue;
		bool didSet = false;

		if (gfxValue.IsString()) {
			sValue = stripPrefix('s');
			gfxValue.SetString(sValue.c_str());
			didSet = true;
		}
		else if (gfxValue.IsStringW()) {
			sValue = stripPrefix('s');
			wValue = std::wstring(sValue.begin(), sValue.end());
			gfxValue.SetStringW(wValue.c_str());
			didSet = true;
		}
		else if (gfxValue.IsNumber()) {
			sValue = stripPrefix('n');
			double d = 0;
			auto [p, ec] = std::from_chars(sValue.data(), sValue.data() + sValue.size(), d);
			if (sValue.empty() || ec != std::errc() || p != sValue.data() + sValue.size()) {
				logger::error("menuName[{}] target[{}] is a number, but value[{}] is not a valid number.", menuName, target, value);
				return false;
			}
			gfxValue.SetNumber(d);
			didSet = true;
		}
		else if (gfxValue.IsBool()) {
			gfxValue.SetBoolean(gfuncs::StringToBool(stripPrefix('b')));
			didSet = true;
		}
		else if (gfxValue.IsArray()) {
			didSet = SetArrayElementsFromString(value, gfxValue, mv, true);   //edits the array in place
		}
		
		else if (gfxValue.IsObject() || gfxValue.IsDisplayObject()){
			if (value.size() == 2){
				if (value[1] == ':'){
					if (value[0] == 'x' || value[0] == 'X'){
						gfxValue.SetNull();
						didSet = true;
					}
				}
			}
		}
		
		if (!didSet) {
			logger::error("menuName[{}] target[{}] type[{}] can't be set to [{}]. Must be a string, number, bool, array, x: (null) or o: (unchanged)",
				menuName, target, GetGFxTypeString(static_cast<int>(gfxValue.GetType())), value);
		}

		if (didSet && !gfxValue.IsArray()) {
			mv->SetVariable(target.c_str(), gfxValue);
		}
		return didSet;
	}
	
	//Invokes the ActionScript function at target. Example:
	// function AttemptEquip(aiSlot: Number, abCheckOverList: Boolean): Void  // defined in InventoryMenu.as. Equips highlighted entry in inventory menu.
	//args[0] = "0"
	//args[1] = "true"
	//InvokeUiTargetFunction("InventoryMenu", "_root.Menu_mc.AttemptEquip", args).
	//Arg types come from the strings themselves; see ParseUiArg.
	//Returns false if the menu isn't open, the target doesn't exist, or an arg is invalid.
	//The call itself runs on the UI thread shortly after this returns.
	bool InvokeUiTargetFunction(RE::StaticFunctionTag*, std::string menuName, std::string target, std::vector<std::string> args) {
		logger::trace("menuName[{}] target[{}] args[{}]", menuName, target, args);
		
		auto mv = GetMenuMovie(menuName);
		if (!mv) {
			logger::warn("menu [{}] is not open", menuName);
			return false;
		}

		RE::GFxValue fn;
		if (!mv->GetVariable(&fn, target.c_str()) || fn.IsUndefined() || fn.IsNull()) {
			logger::warn("menu [{}] target [{}] not found", menuName, target);
			return false;
		}

		//validate args now so Papyrus gets false for a bad number
		for (auto& a : args) {
			RE::GFxValue gfx;
			if (!ParseUiArg(a, gfx, mv, false)) { //only validate
				return false;
			}
		}

		auto* tasks = SKSE::GetTaskInterface();
		if (!tasks) {
			return false;
		}

		tasks->AddUITask([menuName = std::move(menuName), target = std::move(target), args = std::move(args)]() {
			auto mv = GetMenuMovie(menuName);
			if (!mv) {
				return;
			}

			std::vector<RE::GFxValue> gfxArgs(args.size());
			for (std::size_t i = 0; i < args.size(); i++) {
				ParseUiArg(args[i], gfxArgs[i], mv, true);   //strings point into args, which lives until the task ends
			}

			RE::GFxValue result;
			if (!mv->Invoke(target.c_str(), &result, gfxArgs.data(), static_cast<std::uint32_t>(gfxArgs.size()))) {
				logger::warn("Invoke [{}] on menu [{}] failed", target, menuName);
				return;
			}
			logger::trace("Invoked [{}] on menu [{}], result type[{}] value[{}]",
				target, menuName, GetGFxTypeString(static_cast<int>(result.GetType())), GetGfxValueAsString(result));
		});

		return true;
	}
	
	std::string InvokeUiTargetFunctionWithReturn(RE::StaticFunctionTag*, std::string menuName, std::string target, std::vector<std::string> args)
	{
		logger::trace("menuName[{}] target[{}] args[{}]", menuName, target, args);
		
		auto mv = GetMenuMovie(menuName);
		if (!mv) {
			logger::warn("menu [{}] is not open", menuName);
			return "";
		}

		RE::GFxValue fn;
		if (!mv->GetVariable(&fn, target.c_str()) || fn.IsUndefined() || fn.IsNull()) {
			logger::warn("menu [{}] target [{}] not found", menuName, target);
			return "";
		}

		//validate args now so Papyrus gets false for a bad number
		for (auto& a : args) {
			RE::GFxValue gfx;
			if (!ParseUiArg(a, gfx, mv, false)) { //only validate
				return "";
			}
		}

		auto* tasks = SKSE::GetTaskInterface();
		if (!tasks) {
			return "";
		}

		std::vector<RE::GFxValue> gfxArgs(args.size());
		for (std::size_t i = 0; i < args.size(); i++) {
			ParseUiArg(args[i], gfxArgs[i], mv, true);   //strings point into args, which lives until the task ends
		}

		RE::GFxValue result;
		if (!mv->Invoke(target.c_str(), &result, gfxArgs.data(), static_cast<std::uint32_t>(gfxArgs.size()))) {
			logger::warn("Invoke [{}] on menu [{}] failed", target, menuName);
			return "";
		}
		
		logger::trace("Invoked [{}] on menu [{}], result type[{}] value[{}]",
			target, menuName, GetGFxTypeString(static_cast<int>(result.GetType())), GetGfxValueAsString(result));
		
		return GetGfxValueAsString(result);
	}
	
    std::vector<std::string> GetUiTargetMembers(RE::StaticFunctionTag*, std::string menuName, std::string target) {
        std::vector<std::string> members;
        auto gfxp = GetUITargetGfx(menuName, target);
        if (gfxp.second == true) {
            int gfxtype = static_cast<int>(gfxp.first.GetType());
            std::string sType = GetGFxTypeString(gfxtype);
            std::string sValue = GetGfxValueAsString(gfxp.first);
            logger::debug("Getting members for menuName[{}] target[{}] type[{}] value[{}]", menuName, target, sType, sValue);

            if (gfxtype < 2 || gfxtype > 5) {
                gfxp.first.VisitMembers([&]([[maybe_unused]] const char* name, const RE::GFxValue& value) {
                    std::string s = { name };
                    members.push_back(s);
                    logger::debug("member[{}]", s);
                });
            }
        }
        else {
            logger::warn("couldn't find menuName[{}] target[{}]", menuName, target);
        }
        return members;
    }

    std::vector<std::string> GetUiTargetMembersData(RE::StaticFunctionTag*, std::string menuName, std::string target) {
        std::vector<std::string> members;
        auto gfxp = GetUITargetGfx(menuName, target);
        if (gfxp.second == true) {
            int gfxtype = static_cast<int>(gfxp.first.GetType());
            std::string sType = GetGFxTypeString(gfxtype);
            std::string sValue = GetGfxValueAsString(gfxp.first);
            logger::debug("Getting data for menuName[{}] target[{}] type[{}] value[{}]", menuName, target, sType, sValue);

            if (gfxtype < 2 || gfxtype > 5) {
                gfxp.first.VisitMembers([&]([[maybe_unused]] const char* name, const RE::GFxValue& value) {
                    gfxtype = static_cast<int>(gfxp.first.GetType());
                    sType = GetGFxTypeString(gfxtype);
                    sValue = GetGfxValueAsString(value);
                    std::string sName = { name };
                    sName = (target + "." + sName);
                    std::string s = std::format("type[{}] value[{}] member[{}]", sType, sValue, sName);
                    members.push_back(s);
                    logger::debug("{}", s);
                });
            }
        }
        else {
            logger::warn("couldn't find menuName[{}] target[{}]", menuName, target);
        }
        return members;
    }

	//Members that point back up or sideways in the tree. Following them turns the walk into
	//a loop (_parent -> child -> _parent ...) or wanders the whole movie via _root/_global.
	const std::unordered_set<std::string_view> kSkipMembers = {
		"_parent", "_root", "_global", "_level0", "this",
		"__proto__", "prototype", "constructor", "__constructor__", "__resolve"
	};

	bool IsTraversable(const RE::GFxValue& a_value) {
		return a_value.IsObject() || a_value.IsArray() || a_value.IsDisplayObject();
	}

	void FindMemberRecursive(const RE::GFxValue& a_node, const std::string& a_path, const char* a_memberName,
	int a_depth, int a_maxDepth, std::size_t& a_visited, std::size_t a_maxVisited, std::vector<std::string>& a_results) {
		
		if (a_depth > a_maxDepth || a_visited >= a_maxVisited) {
			return;
		}
		++a_visited;

		//HasMember follows the prototype chain, like `in` in ActionScript. That matters here:
		//class methods such as SetBookText live on the class prototype, not on the instance,
		//so VisitMembers on the instance may never list them -- but HasMember still finds them.
		if (a_node.HasMember(a_memberName)) {
			RE::GFxValue found;
			std::string sType = "unknown";
			if (a_node.GetMember(a_memberName, &found)) {
				sType = GetGFxTypeString(static_cast<int>(found.GetType()));
			}
			std::string s = std::format("{}.{} type[{}]", a_path, a_memberName, sType);
			logger::trace("{}", s);
			a_results.push_back(std::move(s));
		}

		a_node.VisitMembers([&](const char* a_name, const RE::GFxValue& a_value) {
			if (!a_name || kSkipMembers.contains(a_name) || !IsTraversable(a_value)) {
				return;
			}
			FindMemberRecursive(a_value, a_path + "." + a_name, a_memberName,
				a_depth + 1, a_maxDepth, a_visited, a_maxVisited, a_results);
		});
	}

	//Search any GFx movie, starting at startPath (e.g. "_root"), for objects that have memberName.
	std::vector<std::string> FindMovieMembers(RE::GFxMovieView* a_movie, const std::string& a_startPath, const std::string& a_memberName, int a_maxDepth) {
		std::vector<std::string> results;

		if (!a_movie) {
			// logger::warn("no movie");
			return results;
		}

		RE::GFxValue start;
		if (!a_movie->GetVariable(&start, a_startPath.c_str()) || !IsTraversable(start)) {
			// logger::warn("[{}] not found or not an object", a_startPath);
			return results;
		}

		constexpr std::size_t kMaxVisited = 5000;
		std::size_t visited = 0;

		FindMemberRecursive(start, a_startPath, a_memberName.c_str(),
			0, (a_maxDepth > 0 ? a_maxDepth : 6), visited, kMaxVisited, results);

		std::sort(results.begin(), results.end());
		results.erase(std::unique(results.begin(), results.end()), results.end());

		logger::trace("FindMovieMember start[{}] member[{}]: visited[{}] objects, found[{}]",
			a_startPath, a_memberName, visited, results.size());

		return results;
	}
	
	std::vector<std::string> FindUiMember(RE::StaticFunctionTag*, std::string menuName, std::string target, std::string memberName, int maxDepth) {
		if (menuName.empty() || target.empty() || memberName.empty()) {
			return {};
		}

		auto mv = GetMenuMovie(menuName);
		if (!mv) {
			logger::warn("menu [{}] is not open", menuName);
			return {};
		}

		return FindMovieMembers(mv.get(), target, memberName, maxDepth);
	}

		//Images used by SetBookMenuText that the book's original text didn't have.
	//All access is on the UI thread (UI tasks and MenuOpenCloseEvent), so no lock is needed.
	namespace bookImages {
		std::vector<std::unique_ptr<RE::BSScaleformExternalTexture>> extraTextures;

		RE::BSScaleformImageLoader* GetImageLoader() {
			auto* sfm = RE::BSScaleformManager::GetSingleton();
			return sfm ? sfm->imageLoader.get() : nullptr;
		}

		void ReleaseAll() {
			auto* loader = GetImageLoader();
			for (auto& tex : extraTextures) {
				if (loader) {
					loader->RemoveTexture(*tex);
				}
				//~BSScaleformExternalTexture calls ReleaseTexture
			}
			extraTextures.clear();
		}

		class BookMenuCloseSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
		public:
			static BookMenuCloseSink* GetSingleton() {
				static BookMenuCloseSink singleton;
				return &singleton;
			}

			bool sinkAdded = false;
			
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
				RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
				if (!event){
					return RE::BSEventNotifyControl::kContinue;
				}
				
				if (IsBadReadPtr(event, sizeof(RE::MenuOpenCloseEvent))){
					return RE::BSEventNotifyControl::kContinue;
				}
				
				if (!event->opening && event->menuName == RE::BookMenu::MENU_NAME) {
					ReleaseAll();
					auto* bookMenuCloseSink = BookMenuCloseSink::GetSingleton();
					if (bookMenuCloseSink->sinkAdded){
						if (auto* ui = RE::UI::GetSingleton()) {
							bookMenuCloseSink->sinkAdded = false;
							ui->RemoveEventSink<RE::MenuOpenCloseEvent>(bookMenuCloseSink);
						}
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		//"...src='img://Textures/Interface/Books/x.png'..." -> "Textures/Interface/Books/x.png"
		std::vector<std::string> ExtractImagePaths(const std::string& a_text) {
			std::vector<std::string> paths;
			constexpr std::string_view kScheme = "img://";

			std::size_t pos = 0;
			while ((pos = a_text.find(kScheme, pos)) != std::string::npos) {
				pos += kScheme.size();
				const std::size_t end = a_text.find_first_of("'\" >", pos);
				if (end == std::string::npos) {
					break;
				}
				if (end > pos) {
					paths.emplace_back(a_text.substr(pos, end - pos));
				}
				pos = end;
			}
			return paths;
		}

		bool IsLoaded(RE::BookMenu* a_menu, const std::string& a_path) {
			for (auto& tex : a_menu->GetRuntimeData().bookTextures) {
				if (tex.filePath.c_str() && _stricmp(tex.filePath.c_str(), a_path.c_str()) == 0) {
					return true;
				}
			}
			for (auto& tex : extraTextures) {
				if (tex->filePath.c_str() && _stricmp(tex->filePath.c_str(), a_path.c_str()) == 0) {
					return true;
				}
			}
			return false;
		}

		//Call on the UI thread before SetBookText.
		void LoadImagesForText(RE::BookMenu* a_menu, const std::string& a_text) {
			auto* loader = GetImageLoader();
			if (!loader) {
				logger::warn("SetBookMenuText: no Scaleform image loader");
				return;
			}

			for (auto& path : ExtractImagePaths(a_text)) {
				if (IsLoaded(a_menu, path)) {
					continue;
				}

				auto tex = std::make_unique<RE::BSScaleformExternalTexture>();
				if (!tex->LoadPNG(RE::BSFixedString(path.c_str()))) {
					logger::warn("SetBookMenuText: failed to load image [{}]", path);
					continue;
				}

				loader->AddTexture(*tex);
				logger::trace("SetBookMenuText: loaded image [{}]", path);
				extraTextures.push_back(std::move(tex));
			}
			
			if (extraTextures.size() > 0){ //only need the event sink to listen for book menu closed if added extra textures
				auto* bookMenuCloseSink = BookMenuCloseSink::GetSingleton();
				if (!bookMenuCloseSink->sinkAdded){
					if (auto* ui = RE::UI::GetSingleton()) {
						bookMenuCloseSink->sinkAdded = true;
						ui->AddEventSink<RE::MenuOpenCloseEvent>(bookMenuCloseSink);
					}
				}
			}
		}
	}
	
	//Set book text in opened book menu. Us SetFormDescription on book to keep the text permanent.
	bool SetBookMenuText(RE::StaticFunctionTag*, std::string text) {
		auto* ui = RE::UI::GetSingleton();
		if (!ui || !ui->IsMenuOpen(RE::BookMenu::MENU_NAME)) {
			logger::warn("Book Menu is not open");
			return false;
		}
		
		auto* tasks = SKSE::GetTaskInterface(); 
		if (!tasks) {
			return false;
		}

		tasks->AddUITask([text = std::move(text)]() {
			auto* ui = RE::UI::GetSingleton();
			RE::GPtr<RE::BookMenu> bookMenu = ui ? ui->GetMenu<RE::BookMenu>(RE::BookMenu::MENU_NAME) : nullptr;
			if (!bookMenu) {
				return;
			}

			auto* movie = bookMenu->GetRuntimeData().book.get();
			if (!movie) {
				return;
			}

			RE::GFxValue bookMc;
			if (!movie->GetVariable(&bookMc, "_root.BookMenu_mc") || !bookMc.IsDisplayObject()) {
				logger::warn("_root.BookMenu_mc not found");
				return;
			}

			bookImages::LoadImagesForText(bookMenu.get(), text);
			
			//1. stop a pagination pass that's still running, so it can't write into the new state.
			//   Normally it has already finished (CalculatePagination does every line in one call).
			RE::GFxValue paginationIndex;
			if (bookMc.GetMember("iPaginationIndex", &paginationIndex) &&
				paginationIndex.IsNumber() && paginationIndex.GetNumber() != -1) {
				RE::GFxValue arg;
				arg.SetNumber(paginationIndex.GetNumber());
				movie->Invoke("_global.clearInterval", nullptr, &arg, 1);
			}

			//2. remove the cached page clips -- they still show the old text
			RE::GFxValue pages;
			if (bookMc.GetMember("BookPages", &pages) && pages.IsArray()) {
				for (std::uint32_t i = 0; i < pages.GetArraySize(); i++) {
					RE::GFxValue page;
					if (pages.GetElement(i, &page) && page.IsDisplayObject()) {
						page.Invoke("removeMovieClip", nullptr, nullptr, 0);
					}
				}
			}

			//3. reset to what the constructor sets
			RE::GFxValue emptyPages, emptyPageInfo, zero;
			movie->CreateArray(&emptyPages);
			movie->CreateArray(&emptyPageInfo);
			zero.SetNumber(0);

			bookMc.SetMember("BookPages", emptyPages);
			bookMc.SetMember("PageInfoA", emptyPageInfo);
			bookMc.SetMember("iPageSetIndex", zero);
			bookMc.SetMember("iLeftPageNumber", zero);

			//4. new text -- notes and scrolls use a single page layout
			bool isNote = false;
			RE::GFxValue bNoteGfx;
			if (bookMc.GetMember("bNote", &bNoteGfx)){
				logger::trace("bNote in book menu found");
				isNote = bNoteGfx.GetBool();
			}
			else {
				logger::trace("bNote in book menu not found");
			}
				
			// if (auto* book = bookMenu->GetTargetForm()) {
			// 	logger::trace("book in book menu found");
			// 	isNote = book->IsNote() || book->IsNoteScroll();
			// }
			// else {
			// 	logger::warn("book in book menu not found");
			// }

			RE::GFxValue args[2];
			args[0].SetString(text.c_str());
			args[1].SetBoolean(isNote);

			
			if (!bookMc.Invoke("SetBookText", nullptr, args, 2)) {
				logger::warn("SetBookText invoke failed");
				return;
			}

			//5. paginate now rather than waiting for SetBookText's 30ms interval. CalculatePagination
			//   processes every line, clears its own interval, then calls UpdatePages.
			bookMc.Invoke("CalculatePagination", nullptr, nullptr, 0);

			logger::trace("text replaced, isNote[{}]", isNote);
		});

		return true;
	}
	
	// Returns [left, top, right, bottom] in the menu's _root coordinates.
	// target empty: the visible area of the menuName menu.
	// Empty array if the menu isn't open, or the target isn't found or has nothing drawn in it.
	std::vector<float> GetUITargetVisibleRect(RE::StaticFunctionTag*, std::string menuName, std::string target) {
		std::vector<float> result;
		auto* ui = RE::UI::GetSingleton();
		if (!ui) {
			return result;
		}
		auto menu = ui->GetMenu(menuName); 
		if (!menu || !menu->uiMovie) {
			return result;
		}

		if (target.empty()) {
			RE::GRectF rect = menu->uiMovie->GetVisibleFrameRect();
			result = { rect.left, rect.top, rect.right, rect.bottom };
			return result;
		}

		RE::GFxValue clip;
		if (!menu->uiMovie->GetVariable(&clip, target.c_str())) {
			
			logger::warn("GetMenuVisibleRect: target {} not found in menu {}", target, menuName);
			return result;
		}

		if (!clip.IsDisplayObject()){
			logger::warn("GetMenuVisibleRect: target {} not a display object in menu {}", target, menuName);
		}
		
		RE::GFxValue root;
		if (!menu->uiMovie->GetVariable(&root, "_root")) {
			return result;
		}

		// clip.getBounds(_root) returns { xMin, xMax, yMin, yMax } in _root coordinates
		RE::GFxValue bounds;
		if (!clip.Invoke("getBounds", &bounds, &root, 1) || !bounds.IsObject()) {
			return result;
		}

		RE::GFxValue xMin, yMin, xMax, yMax;
		if (!bounds.GetMember("xMin", &xMin) || !bounds.GetMember("yMin", &yMin) ||
			!bounds.GetMember("xMax", &xMax) || !bounds.GetMember("yMax", &yMax)) {
			
			return result;
		}

		if (!xMin.IsNumber() || !yMin.IsNumber() || !xMax.IsNumber() || !yMax.IsNumber()){
			return result;
		}
		
		// a clip with nothing drawn in it returns xMin > xMax (6710886.4 / -6710886.4)
		if (xMin.GetNumber() > xMax.GetNumber() || yMin.GetNumber() > yMax.GetNumber()) {
			return result;
		}

		result = {
			static_cast<float>(xMin.GetNumber()), static_cast<float>(yMin.GetNumber()),
			static_cast<float>(xMax.GetNumber()), static_cast<float>(yMax.GetNumber())
		};
		return result;
	}

	// Screen resolution from SkyrimPrefs.ini [Display], in case you want it for something else. [width, height] 
	std::vector<std::int32_t> GetScreenResolution(RE::StaticFunctionTag*) {
		std::vector<std::int32_t> result{ 0, 0 };
		auto* prefs = RE::INIPrefSettingCollection::GetSingleton();
		if (prefs) {
			if (auto* w = prefs->GetSetting("iSize W:Display")) result[0] = w->GetInteger();
			if (auto* h = prefs->GetSetting("iSize H:Display")) result[1] = h->GetInteger();
		}
		return result;
	}
	
//  ===================================================================================================================
	// lists the icon paths a .swf offers, in the format the EVM icon tags / SetOptionIcons use:
	//   "path|Symbol|frame"   an exported symbol at a frame number
	//   "path|Symbol|label"   an exported symbol at a frame label
	//   "path|Symbol"         an exported symbol with one frame
	//   "path||label"         the .swf's own timeline at a frame label
	//
	// Reads the file itself (loose or from a BSA): the ExportAssets tags give the exported names, DefineSprite tags give
	// each symbol's frame count and frame labels. Handles FWS / GFX (uncompressed) and CWS / CFX (zlib). ZWS (LZMA) isn't supported.
	//
	// Needs zlib.

	namespace uiImagePaths {

		// bounds checked little endian reader. Any read past the end sets failed and returns 0 / "".
		struct Reader {
			const std::uint8_t* data;
			std::size_t size;
			std::size_t pos = 0;
			bool failed = false;

			bool Has(std::size_t n) {
				if (failed || pos + n > size) {
					failed = true;
					return false;
				}
				return true;
			}

			std::uint8_t U8() {
				if (!Has(1)) {
					return 0;
				}
				return data[pos++];
			}

			std::uint16_t U16() {
				if (!Has(2)) {
					return 0;
				}
				std::uint16_t v = static_cast<std::uint16_t>(data[pos] | (data[pos + 1] << 8));
				pos += 2;
				return v;
			}

			std::uint32_t U32() {
				if (!Has(4)) {
					return 0;
				}
				std::uint32_t v = static_cast<std::uint32_t>(data[pos]) | (static_cast<std::uint32_t>(data[pos + 1]) << 8) |
								(static_cast<std::uint32_t>(data[pos + 2]) << 16) | (static_cast<std::uint32_t>(data[pos + 3]) << 24);
				pos += 4;
				return v;
			}

			// null terminated
			std::string String(std::size_t end) {
				std::string s;
				while (pos < end && pos < size && data[pos] != 0) {
					s += static_cast<char>(data[pos++]);
				}
				if (pos < end && pos < size) {
					pos++;  // the 0
				} else {
					failed = true;
				}
				return s;
			}

			void Skip(std::size_t n) {
				if (Has(n)) {
					pos += n;
				}
			}
		};

		struct TagHeader {
			std::uint16_t code = 0;
			std::uint32_t length = 0;
			std::size_t start = 0;  // where the tag's data starts
		};

		TagHeader ReadTagHeader(Reader& r) {
			TagHeader t;
			std::uint16_t codeAndLength = r.U16();
			t.code = codeAndLength >> 6;
			t.length = codeAndLength & 0x3F;
			if (t.length == 0x3F) {
				t.length = r.U32();  // long tag
			}
			t.start = r.pos;
			return t;
		}

		constexpr std::uint16_t kEnd = 0;
		constexpr std::uint16_t kShowFrame = 1;
		constexpr std::uint16_t kDefineSprite = 39;
		constexpr std::uint16_t kFrameLabel = 43;
		constexpr std::uint16_t kExportAssets = 56;

		struct Sprite {
			std::uint16_t frameCount = 0;
			std::vector<std::string> labels;
		};

		// reads the tags from r.pos to end. Labels found are added to labels, sprites to sprites, exports to exports.
		void ReadTags(Reader& r, std::size_t end, std::vector<std::string>& labels,
					std::unordered_map<std::uint16_t, Sprite>* sprites,
					std::vector<std::pair<std::uint16_t, std::string>>* exports) {
			while (!r.failed && r.pos < end) {
				TagHeader t = ReadTagHeader(r);
				if (r.failed) {
					return;
				}
				std::size_t tagEnd = t.start + t.length;
				if (tagEnd > end) {
					r.failed = true;
					return;
				}

				switch (t.code) {
					case kEnd:
						r.pos = tagEnd;
						return;

					case kFrameLabel: {
						std::string label = r.String(tagEnd);
						if (!label.empty() && std::find(labels.begin(), labels.end(), label) == labels.end()) {
							labels.push_back(label);
						}
						break;
					}

					case kDefineSprite:
						if (sprites) {
							std::uint16_t id = r.U16();
							Sprite sprite;
							sprite.frameCount = r.U16();
							ReadTags(r, tagEnd, sprite.labels, nullptr, nullptr);  // a sprite's own timeline
							r.failed = false;  // a broken sprite shouldn't stop the rest of the file
							(*sprites)[id] = std::move(sprite);
						}
						break;

					case kExportAssets:
						if (exports) {
							std::uint16_t count = r.U16();
							for (std::uint16_t i = 0; i < count && !r.failed; i++) {
								std::uint16_t id = r.U16();
								std::string name = r.String(tagEnd);
								if (!r.failed && !name.empty()) {
									exports->emplace_back(id, name);
								}
							}
						}
						break;
				}

				r.failed = false;
				r.pos = tagEnd;  // always continue after the tag, whatever was read
			}
		}

		// "skyui/mapmarkerart.swf" -> "Interface\skyui\mapmarkerart.swf", "../MapMarkers/x.swf" -> "MapMarkers\x.swf"
		std::string ToDataPath(std::string path) {
			std::replace(path.begin(), path.end(), '\\', '/');
			while (!path.empty() && path.front() == '/') {
				path.erase(0, 1);
			}
			if (path.rfind("../", 0) == 0) {
				path.erase(0, 3);  // Data/Interface/../x = Data/x
			} else {
				path = "Interface/" + path;
			}
			std::replace(path.begin(), path.end(), '/', '\\');
			return path;
		}

		bool ReadFile(const std::string& dataPath, std::vector<std::uint8_t>& bytes) {
			RE::BSResourceNiBinaryStream stream(dataPath);
			if (!stream.good()) {
				return false;
			}
			
			RE::BSResource::Stream* source = stream.stream.get();

			std::uint64_t sought = 0;
			source->DoSeek(0, RE::BSResource::SeekMode::kSet, sought);  // from the start

			std::uint8_t buffer[64 * 1024];
			while (true) {
				std::uint64_t read = 0;
				auto error = source->DoRead(buffer, sizeof(buffer), read);
				if (error != RE::BSResource::ErrorCode::kNone || read == 0) {
					break;
				}
				bytes.insert(bytes.end(), buffer, buffer + read);
				if (read < sizeof(buffer)) {
					break;
				}
			}
			
			return !bytes.empty();
		}
	}

	std::vector<std::string> GetUiSwfImagePaths(RE::StaticFunctionTag*, std::string swfPath, bool includeFrames, bool includeLabels) {
		using namespace uiImagePaths;
		std::vector<std::string> v;

		std::string dataPath = ToDataPath(swfPath);
		std::vector<std::uint8_t> file;
		if (!ReadFile(dataPath, file)) {
			logger::warn("couldn't load file: [{}] ({})", swfPath, dataPath);
			return v;
		}

		if (file.size() < 8) {
			logger::warn("not a .swf: [{}]", swfPath);
			return v;
		}

		// header: signature (3), version (1), uncompressed length incl. this header (4)
		char sig0 = static_cast<char>(file[0]);
		bool knownSig = (file[1] == 'W' && file[2] == 'S' && (sig0 == 'F' || sig0 == 'C' || sig0 == 'Z')) ||
						(file[1] == 'F' && file[2] == 'X' && (sig0 == 'G' || sig0 == 'C'));
		if (!knownSig) {
			logger::warn("not a .swf / .gfx: [{}]", swfPath);
			return v;
		}
		if (sig0 == 'Z') {
			logger::warn("LZMA compressed .swf isn't supported: [{}]", swfPath);
			return v;
		}

		std::uint32_t fullLength = file[4] | (file[5] << 8) | (file[6] << 16) | (static_cast<std::uint32_t>(file[7]) << 24);

		std::vector<std::uint8_t> body;  // everything after the 8 byte header
		if (sig0 == 'C') {
			if (fullLength < 8 || fullLength > 512u * 1024 * 1024) {
				logger::warn("bad length in [{}]", swfPath);
				return v;
			}
			uLongf bodyLength = fullLength - 8;
			body.resize(bodyLength);
			int result = uncompress(body.data(), &bodyLength, file.data() + 8, static_cast<uLong>(file.size() - 8));
			if (result != Z_OK && result != Z_BUF_ERROR) {  // Z_BUF_ERROR: some tools write a wrong length, keep what was read
				logger::warn("couldn't decompress [{}] (zlib {})", swfPath, result);
				return v;
			}
			body.resize(bodyLength);
		} else {
			body.assign(file.begin() + 8, file.end());
		}
		file.clear();

		Reader r{ body.data(), body.size() };

		// frame size RECT: 5 bits for the field size, then 4 fields of that size
		std::uint8_t nBits = r.U8() >> 3;
		std::size_t rectBits = 5 + 4 * static_cast<std::size_t>(nBits);
		r.pos = (rectBits + 7) / 8;
		r.U16();                                  // frame rate
		std::uint16_t rootFrameCount = r.U16();   // the .swf's own timeline
		if (r.failed) {
			logger::warn("bad header in [{}]", swfPath);
			return v;
		}

		std::vector<std::string> rootLabels;
		std::unordered_map<std::uint16_t, Sprite> sprites;
		std::vector<std::pair<std::uint16_t, std::string>> exports;
		ReadTags(r, body.size(), rootLabels, &sprites, &exports);

		// exported symbols (only sprites: those can be attached and given a frame)
		for (auto& [id, name] : exports) {
			if (name.rfind("__Packages.", 0) == 0) {
				continue;  // compiled AS2 classes, not art
			}
			
			auto it = sprites.find(id);
			if (it == sprites.end()) {
				continue;  // a bitmap, sound, font... not something attachMovie gives a clip for
			}
			const Sprite& sprite = it->second;
			std::string base = swfPath + "|" + name;

			bool addedFrames = false;
			if (includeFrames && sprite.frameCount > 1) {
				for (std::uint16_t f = 1; f <= sprite.frameCount; f++) {
					v.push_back(base + "|" + std::to_string(f));
				}
				addedFrames = true;
			}

			bool addedLabels = false;
			if (includeLabels) {
				for (auto& label : sprite.labels) {
					v.push_back(base + "|" + label);
					addedLabels = true;
				}
			}

			if (!addedFrames && !addedLabels) {
				v.push_back(base);  // one frame, or frames / labels not wanted: the symbol as it is
			}
		}

		// the .swf's own timeline
		if (includeLabels) {
			for (auto& label : rootLabels) {
				v.push_back(swfPath + "||" + label);
			}
		}
		if (includeFrames && rootFrameCount > 1 && exports.empty()) {
			for (std::uint16_t f = 1; f <= rootFrameCount; f++) {
				v.push_back(swfPath + "||" + std::to_string(f));
			}
		}
		if (v.empty()) {
			v.push_back(swfPath);  // nothing exported: the .swf as it is
		}

		logger::info("[{}] {} exports, {} paths", swfPath, exports.size(), v.size());
		return v;
	}


//UiTargetChanged events ===================================================================================================================
	
	//forward declaration
	void RemoveUiTargetEvent(std::string menuName, std::string target);
	
	std::mutex uiTargetChangedMutex;
	
	struct UITargetChangedUpdateLoop {
		std::atomic<bool> running{ false };
		
		UITargetChangedUpdateLoop(std::string sMenuName, std::string sTarget, std::string startValue, RE::VMHandle handle){
			std::lock_guard lock(registeredHandlesMutex);
			menuName = sMenuName;
			target = sTarget;
			currentValue = startValue;
			registeredHandles.insert(handle);
			StartPolling();
		}
		
		bool AddHandle(RE::VMHandle handle){
			std::lock_guard lock(registeredHandlesMutex);
			if (registeredHandles.find(handle) == registeredHandles.end()){
				registeredHandles.insert(handle);
				StartPolling(); //only starts if not already polling.
				return true;
			}
			
			return false;
		}
		
		bool RemoveHandle(RE::VMHandle handle){
			std::lock_guard lock(registeredHandlesMutex);
			auto it = registeredHandles.find(handle);
			if (it != registeredHandles.end()){
				registeredHandles.erase(it);
				return true;
			}
			
			return false;
		}
		
		bool HasHandle(RE::VMHandle handle){
			std::lock_guard lock(registeredHandlesMutex);
			return (registeredHandles.find(handle) != registeredHandles.end());
		}
		
	private:
	
		struct TaskGuard {
			std::atomic<int>& numOfTasksRef;
			
			TaskGuard(std::atomic<int>& tasks) : numOfTasksRef(tasks) {}
			
			~TaskGuard() { 
				numOfTasksRef--;
				// logger::debug("frame update"); 
			}
		};
		
		void PollingStateTask() { // main thread -- RE:: is safe here 
			TaskGuard guard(numOfTasks); // decrements on any exit path, including an exception
			std::lock_guard lock(registeredHandlesMutex); //use here?
			
			if (registeredHandles.empty()){
				running.exchange(false); //no handles, stop polling
				return;
			}
			
			auto uiTargetValue = GetUiTargetValueAsStringCpp(menuName, target);
			if (!uiTargetValue){
				running.exchange(false); //target not found and menuName menu no longer open, stop polling.
				return;
			}
			
			std::string value = uiTargetValue.value();
			
			if (value != currentValue){
				currentValue = value;
				auto* args = RE::MakeFunctionArguments((std::string)menuName, (std::string)target, (std::string)value);
				gfuncs::SendEvents(registeredHandles, sEvent, args);
			}
		} 

		void StartPolling() {
			if (running.exchange(true)) { //only start polling if not already polling
				return; 
			}
			
			std::thread([&] {
				//iFrameUpdateInterval was used as frames to update in previous hook version, set from the ini file
				//convert to approx fps in milliseconds
				int millisecondsFps = 1000 / 60; 
				int tick = sv::iFrameUpdateInterval * millisecondsFps;
				logger::trace("starting OnUITargetChanged polling at [{}] milliseconds. menuName[{}], target[{}]", tick, menuName, target);
				
				while (running.load(std::memory_order_acquire)) {
					if (numOfTasks == 0){
						if (auto* task = SKSE::GetTaskInterface()) {
							numOfTasks++;
							task->AddUITask([&] { PollingStateTask(); });
						}
					}
					
					std::this_thread::sleep_for(std::chrono::milliseconds(tick));
				}
				
				// stops polling if menuName / target is no longer found, or handles is empty. 
				// Remove this struct from uiTargetChangedEvents and let go out of scope. 
				RemoveUiTargetEvent(menuName, target);
			}).detach();
		}
		
		std::atomic<int> numOfTasks = 0;
		std::unordered_set<RE::VMHandle> registeredHandles;
		std::mutex registeredHandlesMutex;
		std::string menuName = "";
		std::string target = "";
		std::string currentValue = "";
		RE::BSFixedString sEvent = "OnUITargetChanged";
	};
	
	std::map<std::pair<std::string, std::string>, std::shared_ptr<UITargetChangedUpdateLoop>> uiTargetChangedEvents;
	
// handle =====================================================================================================================================
	void RemoveUiTargetEvent(std::string menuName, std::string target){
		auto key = std::pair(gfuncs::ToLowerCase(menuName), gfuncs::ToLowerCase(target));
		std::lock_guard lock(uiTargetChangedMutex);
		auto it = uiTargetChangedEvents.find(key);
		if (it != uiTargetChangedEvents.end()){
			if (!it->second->running.load(std::memory_order_acquire)){
				uiTargetChangedEvents.erase(it);
			}
		}
	}	

	bool IsHandleRegisteredForUiTargetChangedEvent(std::string menuName, std::string target, RE::VMHandle& handle){
		if (menuName.empty() || target.empty()){
			return false;
		}
		
		auto key = std::pair(gfuncs::ToLowerCase(menuName), gfuncs::ToLowerCase(target));
		
		std::lock_guard lock(uiTargetChangedMutex);
		
		auto it = uiTargetChangedEvents.find(key);
		if (it != uiTargetChangedEvents.end()){
			return it->second->HasHandle(handle);
		}
		return false;
	}
	
	bool RegisterHandleForUiTargetChangedEvent(std::string menuName, std::string target, RE::VMHandle& handle){
		if (menuName.empty() || target.empty()){
			return false;
		}
		
		auto uiTargetValue = GetUiTargetValueAsStringCpp(menuName, target);
		if (!uiTargetValue){
			return false;
		}
		
		auto key = std::pair(gfuncs::ToLowerCase(menuName), gfuncs::ToLowerCase(target));
		
		std::lock_guard lock(uiTargetChangedMutex);
		
		auto it = uiTargetChangedEvents.find(key);
		if (it != uiTargetChangedEvents.end()){
			return it->second->AddHandle(handle);
		}
		
		std::shared_ptr<UITargetChangedUpdateLoop> loop = std::make_shared<UITargetChangedUpdateLoop>(menuName, target, uiTargetValue.value(), handle);
		uiTargetChangedEvents[key] = loop;
		
		return true;
	}
	
	bool UnregisterHandleForUiTargetChangedEvent(std::string menuName, std::string target, RE::VMHandle& handle){
		if (menuName.empty() || target.empty()){
			return false;
		}
		
		auto key = std::pair(gfuncs::ToLowerCase(menuName), gfuncs::ToLowerCase(target));
		
		std::lock_guard lock(uiTargetChangedMutex);
		
		auto it = uiTargetChangedEvents.find(key);
		if (it != uiTargetChangedEvents.end()){
			return it->second->RemoveHandle(handle);
		}
		
		return false;
	}
	
	int UnregisterHandleForUiTargetChangedEvent_All(RE::VMHandle& handle){
		std::lock_guard lock(uiTargetChangedMutex);
		
		int count = 0;
		for (auto pair : uiTargetChangedEvents){
			if (pair.second){
				if (pair.second->RemoveHandle(handle)){
					count++;
				}
			}
		}
		
		return count;
	}

// form =====================================================================================================================================
	
	bool IsFormRegisteredForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::TESForm* eventReceiver){
		if (!gfuncs::IsFormValid(eventReceiver)){ 
			return false;
		}
		
		auto handle = gfuncs::GetHandle(eventReceiver);
		return IsHandleRegisteredForUiTargetChangedEvent(menuName, target, handle);
	}
	
	bool RegisterFormForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::TESForm* eventReceiver){
		if (!gfuncs::IsFormValid(eventReceiver)){
			return false;
		}
		
		logger::debug("menuName [{}] target[{}] eventReciever{}", menuName, target, gfuncs::GetFormNameAndId(eventReceiver));
		auto handle = gfuncs::GetHandle(eventReceiver);
		return RegisterHandleForUiTargetChangedEvent(menuName, target, handle);
	}
	
	bool UnregisterFormForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::TESForm* eventReceiver){
		if (!gfuncs::IsFormValid(eventReceiver)){
			return false;
		}
		
		logger::debug("menuName [{}] target[{}] eventReciever{}", menuName, target, gfuncs::GetFormNameAndId(eventReceiver));
		auto handle = gfuncs::GetHandle(eventReceiver);
		return UnregisterHandleForUiTargetChangedEvent(menuName, target, handle);
	}
	
	int UnregisterFormForUiTargetChangedEvent_All(RE::StaticFunctionTag*, RE::TESForm* eventReceiver){
		if (!gfuncs::IsFormValid(eventReceiver)){
			return 0;
		}
		
		logger::debug("eventReciever{}", gfuncs::GetFormNameAndId(eventReceiver));
		auto handle = gfuncs::GetHandle(eventReceiver);
		return UnregisterHandleForUiTargetChangedEvent_All(handle); 
	}

// Alias =====================================================================================================================================
	
	bool IsAliasRegisteredForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::BGSBaseAlias* eventReceiver){
		if (!eventReceiver){ 
			return false;
		}
		
		auto handle = gfuncs::GetHandle(eventReceiver);
		return IsHandleRegisteredForUiTargetChangedEvent(menuName, target, handle);
	}
	
	bool RegisterAliasForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::BGSBaseAlias* eventReceiver){
		if (!eventReceiver){
			return false;
		}
		
		logger::debug("menuName [{}] target[{}] eventReciever{}", menuName, target, eventReceiver->aliasName);
		auto handle = gfuncs::GetHandle(eventReceiver);
		return RegisterHandleForUiTargetChangedEvent(menuName, target, handle);
	}
	
	bool UnregisterAliasForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::BGSBaseAlias* eventReceiver){
		if (!eventReceiver){
			return false;
		}
		
		logger::debug("menuName [{}] target[{}] eventReciever{}", menuName, target, eventReceiver->aliasName);
		auto handle = gfuncs::GetHandle(eventReceiver);
		return UnregisterHandleForUiTargetChangedEvent(menuName, target, handle);
	}
	
	int UnregisterAliasForUiTargetChangedEvent_All(RE::StaticFunctionTag*, RE::BGSBaseAlias* eventReceiver){
		if (!eventReceiver){
			return 0;
		}
		
		logger::debug("eventReciever{}", eventReceiver->aliasName);
		auto handle = gfuncs::GetHandle(eventReceiver);
		return UnregisterHandleForUiTargetChangedEvent_All(handle); 
	}
	

// ActiveMagicEffect =====================================================================================================================================
	
	bool IsActiveMagicEffectRegisteredForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::ActiveEffect* eventReceiver){
		if (!eventReceiver){ 
			return false;
		}
		
		auto handle = gfuncs::GetHandle(eventReceiver);
		return IsHandleRegisteredForUiTargetChangedEvent(menuName, target, handle);
	}
	
	bool RegisterActiveMagicEffectForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::ActiveEffect* eventReceiver){
		if (!eventReceiver){
			return false;
		}
		
		logger::debug("menuName [{}] target[{}] eventReciever base effect{}", menuName, target, gfuncs::GetFormNameAndId(eventReceiver->GetBaseObject()));
		auto handle = gfuncs::GetHandle(eventReceiver);
		return RegisterHandleForUiTargetChangedEvent(menuName, target, handle);
	}
	
	bool UnregisterActiveMagicEffectForUiTargetChangedEvent(RE::StaticFunctionTag*, std::string menuName, std::string target, RE::ActiveEffect* eventReceiver){
		if (!eventReceiver){
			return false;
		}
		
		logger::debug("menuName [{}] target[{}] eventReciever base effect{}", menuName, target, gfuncs::GetFormNameAndId(eventReceiver->GetBaseObject()));
		auto handle = gfuncs::GetHandle(eventReceiver);
		return UnregisterHandleForUiTargetChangedEvent(menuName, target, handle);
	}
	
	int UnregisterActiveMagicEffectForUiTargetChangedEvent_All(RE::StaticFunctionTag*, RE::ActiveEffect* eventReceiver){
		if (!eventReceiver){
			return 0;
		}
		
		logger::debug("eventReciever base effect{}", gfuncs::GetFormNameAndId(eventReceiver->GetBaseObject()));
		auto handle = gfuncs::GetHandle(eventReceiver);
		return UnregisterHandleForUiTargetChangedEvent_All(handle); 
	}
	
    bool BindPapyrusFunctions(RE::BSScript::IVirtualMachine* vm) {
        vm->RegisterFunction("ActionScriptArrayArgToStringArray", "DbSkseFunctions", ActionScriptArrayArgToStringArray);
        vm->RegisterFunction("StringArrayToActionScriptArrayArg", "DbSkseFunctions", StringArrayToActionScriptArrayArg);
        vm->RegisterFunction("GetUITargetType", "DbSkseFunctions", GetUiTargetType);
        vm->RegisterFunction("GetUITargetTypeAsString", "DbSkseFunctions", GetUiTargetTypeAsString);
        vm->RegisterFunction("GetUITargetValueAsString", "DbSkseFunctions", GetUiTargetValueAsString);
        vm->RegisterFunction("SetUiTargetValue", "DbSkseFunctions", SetUiTargetValue);
        vm->RegisterFunction("InvokeUiTargetFunction", "DbSkseFunctions", InvokeUiTargetFunction);
        vm->RegisterFunction("InvokeUiTargetFunctionWithReturn", "DbSkseFunctions", InvokeUiTargetFunctionWithReturn);
        vm->RegisterFunction("GetUiTargetMembers", "DbSkseFunctions", GetUiTargetMembers);
        vm->RegisterFunction("GetUiTargetMembersData", "DbSkseFunctions", GetUiTargetMembersData);
        vm->RegisterFunction("FindUiMember", "DbSkseFunctions", FindUiMember);
        vm->RegisterFunction("SetBookMenuText", "DbSkseFunctions", SetBookMenuText);
        vm->RegisterFunction("GetUITargetVisibleRect", "DbSkseFunctions", GetUITargetVisibleRect);
        vm->RegisterFunction("GetScreenResolution", "DbSkseFunctions", GetScreenResolution);
        vm->RegisterFunction("GetUiSwfImagePaths", "DbSkseFunctions", GetUiSwfImagePaths);
		
		//UiTargetChangedEvents
		
		//Form
		vm->RegisterFunction("IsFormRegisteredForUiTargetChangedEvent", "DbSkseEvents", IsFormRegisteredForUiTargetChangedEvent);
		vm->RegisterFunction("RegisterFormForUiTargetChangedEvent", "DbSkseEvents", RegisterFormForUiTargetChangedEvent);
		vm->RegisterFunction("UnregisterFormForUiTargetChangedEvent", "DbSkseEvents", UnregisterFormForUiTargetChangedEvent);
		vm->RegisterFunction("UnregisterFormForUiTargetChangedEvent_All", "DbSkseEvents", UnregisterFormForUiTargetChangedEvent_All);
		
		//Alias
		vm->RegisterFunction("IsAliasRegisteredForUiTargetChangedEvent", "DbSkseEvents", IsAliasRegisteredForUiTargetChangedEvent);
		vm->RegisterFunction("RegisterAliasForUiTargetChangedEvent", "DbSkseEvents", RegisterAliasForUiTargetChangedEvent);
		vm->RegisterFunction("UnregisterAliasForUiTargetChangedEvent", "DbSkseEvents", UnregisterAliasForUiTargetChangedEvent);
		vm->RegisterFunction("UnregisterAliasForUiTargetChangedEvent_All", "DbSkseEvents", UnregisterAliasForUiTargetChangedEvent_All);
		
		//ActiveMagicEffect
		vm->RegisterFunction("IsActiveMagicEffectRegisteredForUiTargetChangedEvent", "DbSkseEvents", IsActiveMagicEffectRegisteredForUiTargetChangedEvent);
		vm->RegisterFunction("RegisterActiveMagicEffectForUiTargetChangedEvent", "DbSkseEvents", RegisterActiveMagicEffectForUiTargetChangedEvent);
		vm->RegisterFunction("UnregisterActiveMagicEffectForUiTargetChangedEvent", "DbSkseEvents", UnregisterActiveMagicEffectForUiTargetChangedEvent);
		vm->RegisterFunction("UnregisterActiveMagicEffectForUiTargetChangedEvent_All", "DbSkseEvents", UnregisterActiveMagicEffectForUiTargetChangedEvent_All);
		
		return true;
    }
}