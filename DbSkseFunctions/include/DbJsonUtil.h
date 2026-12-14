#pragma once

// case SKSE::MessagingInterface::kSaveGame:    DbJsonUtil::OnSaveGame();    break;
// case SKSE::MessagingInterface::kPreLoadGame: DbJsonUtil::OnPreLoadGame(); break;

namespace DbJsonUtil {
	void OnSaveGame();
	void OnPreLoadGame();
	bool BindPapyrusFunctions(RE::BSScript::IVirtualMachine* vm);
}