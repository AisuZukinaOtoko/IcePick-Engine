#pragma once
#include <vector>

namespace IcePickRenderer {
	class SSBO {
	public:
		SSBO();

		void Init(size_t bufferSize);

		template<typename T>
		void UploadData(std::vector<T>& dataVector) {
			UploadDataInternal(dataVector.data(), dataVector.size() * sizeof(T), 0);
		}

		void UploadRawData(void* data, size_t dataSize, size_t offset) {
			UploadDataInternal(data, dataSize, offset);
		}

		void Bind(unsigned int location);

		void UnBind();

		void Destroy();

	private:
		unsigned int m_ID = 0;
		size_t m_MaxBufferSize = 0;
		void UploadDataInternal(void* data, size_t dataSize, size_t offset);
	};
}