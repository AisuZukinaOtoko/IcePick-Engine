#pragma once

namespace IcePick {
	class ManagedResource {
	public:
		void SetResourceManaged(bool isManaged) { m_IsManagedResource = isManaged; }
		bool GetIsResourceManaged() { return m_IsManagedResource; }
	private:
		bool m_IsManagedResource = false;
	};
}