#pragma once

namespace MapMarkerColors {
	void Install();
}

namespace MapMarker {
	void RegisterMapMarkerFrameworkListener();
	bool BindPapyrusFunctions(RE::BSScript::IVirtualMachine* vm);
}
