#include <thread>
#include <fstream>
#include <string>
#include <filesystem>
#include <sstream>
#include "EventSinks.h"
#include "mini/ini.h"
#include "GeneralFunctions.h"
#include "UIGfx.h"
#include "mini/ini.h"
#include "mINIHelper.h"
#include "ConsoleUtil.h"

namespace logger = SKSE::log;

namespace eventSinks {
    RE::UI* ui;
    RE::BSInputDeviceManager* idm;
    RE::ConsoleLog* consoleLog;
    std::string sSetCocLocationConsoleCommand = "setcoconloadlocation";
    bool bAutoSetCocLocation = false; 
    mINI::INIFile CocOnLoadIniFile("Data/SKSE/Plugins/CocOnLoad.ini");
    mINI::INIStructure CocOnLoadIni;

    void SetCocIniLocation(std::string location) {
        CocOnLoadIni["Main"]["sCocLocation"] = location;
        CocOnLoadIniFile.write(CocOnLoadIni);
    }

    void ProcessCommand(std::string command) {
        //wait for commandHistory to be set after entering command
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::string lcommand = command;
        gfuncs::ConvertToLowerCase(lcommand);

        int index = lcommand.find(sSetCocLocationConsoleCommand);
        if (lcommand.find(sSetCocLocationConsoleCommand) == 0) {
            size_t commandSize = sSetCocLocationConsoleCommand.size();
            size_t firstSpaceIndex = lcommand.find(" ");
            
            if (firstSpaceIndex != std::string::npos) {
                std::string commandStart = command.substr(0, firstSpaceIndex);
                ConsoleUtil::RemoveErrorMessageFromCommandHistory(commandStart, 0);
                std::string location = command.substr(commandSize + 1);
                if (location != "") {
                    SetCocIniLocation(location);
                    auto* consoleLog = RE::ConsoleLog::GetSingleton();
                    if (consoleLog) {
                        std::string sCocLocation = mINI::GetIniString(CocOnLoadIni, "Main", "sCocLocation", "Error: couldn't find sCocLocation ini setting.");
                        std::string text = "sCocLocation set to " + sCocLocation;
                        consoleLog->Print(text.c_str());
                    }
                }
            }
        }

        if (bAutoSetCocLocation) {
            if (lcommand.find("coc ") == 0) {
                std::string location = lcommand.substr(4);
                if (location != "") {
                    SetCocIniLocation(location);
                }
            }
        }
    }

    class InputEventSink : public RE::BSTEventSink<RE::InputEvent*> {

    public:
        bool sinkAdded = false;

        RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* eventPtr, RE::BSTEventSource<RE::InputEvent*>*) {
            //logger::trace("input event");
            auto* event = *eventPtr;
            if (!event) {
                return RE::BSEventNotifyControl::kContinue;
            }

            if (ui->IsMenuOpen(RE::Console::MENU_NAME)) {
                if (event->eventType == RE::INPUT_EVENT_TYPE::kButton) {
                    auto* buttonEvent = event->AsButtonEvent();
                    if (buttonEvent) {
                        if (buttonEvent->IsDown()) {
                            if (buttonEvent->GetIDCode() == 28) { //enter key pressed
                                std::string command = ConsoleUtil::GetCommandEntryText();
                                std::thread t(ProcessCommand, command);
                                t.detach();
                            }
                        }
                    }
                }
            }

            return RE::BSEventNotifyControl::kContinue;
        }
    };
    InputEventSink* inputEventSink;

    void Install() {
        logger::trace("Called");

        ui = RE::UI::GetSingleton();
        if (!ui) {
            logger::critical("ui not found, aborting install");
            return;
        }

        idm = RE::BSInputDeviceManager::GetSingleton();
        if (!idm) {
            logger::critical("input device manager not found, aborting install");
            return;
        }
        
        if (!inputEventSink) { inputEventSink = new InputEventSink(); }

        if (!inputEventSink->sinkAdded) {
            idm->AddEventSink(inputEventSink);
        }
    }
}