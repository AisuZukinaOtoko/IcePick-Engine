#pragma once

namespace IcePick {
	class EngineAPI;
}

class WorldSettingsPanel {
public:
	void Render(IcePick::EngineAPI& engineAPI);
private:
	bool m_Open = true;
};