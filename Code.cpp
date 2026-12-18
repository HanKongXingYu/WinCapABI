

#include "pch.h"
#include "Code.h"

#include <iostream>

// 导出函数

void F_PrintTest() {
	LOG_DEBUG("|");
};
WinCap::Graphics::C_GraphicsFactory& F_GetGraphicsFactory() {
	return WinCap::Graphics::C_GraphicsFactory::F_Get_Instance();
}

void 安全释放DLL资源() {
	WinCap::Graphics::C_GraphicsFactory::F_Get_Instance().F_Release();
}


void 测试GraphicDevice更新() {
	auto device = WinCap::Graphics::C_GraphicsFactory::F_Get_Instance().F_Find_GraphicDevice_by_hMonitor();
}


namespace BaseClassModule {
	BS_General::BS_General(std::string in_实例名称, std::string in_父实例路径) :
		m_实例名称(std::move(in_实例名称)),
		m_实例路径(std::format("{}|{}", in_父实例路径, m_实例名称))
	{
		LOG_INFO(std::format("[{}]实例创建, Pointer = 0x{:016x}", m_实例名称, reinterpret_cast<uintptr_t>(this)), m_实例路径, __func__);
	}

	BS_General::~BS_General() {
		LOG_INFO(std::format("[{}]实例析构, Pointer = 0x{:016x}", m_实例名称, reinterpret_cast<uintptr_t>(this)), m_实例路径, __func__);
	}



}


namespace WinCap {
	namespace Graphics {
		void C_GraphicDevice::F_Reset() {
			HRESULT hr = S_OK;
			
			LOG_DEBUG("开始执行", m_实例路径, __func__);
			m_cpID3D11Device = nullptr;
			m_cpID3D11DeviceContext = nullptr;
			m_umap_HMonitor_to_cpIDXGIOutput1.clear();
			

			// 获取对应的适配器接口, 该接口由工厂存储的winrt::com_ptr<::IDXGIAdapter1>,get()而来
			::IDXGIAdapter1* pIDXGIAdapter1 = C_GraphicsFactory::F_Get_Instance().F_Get_pAdapter1_by_LUID(m_LUID);
			if (pIDXGIAdapter1 == nullptr) {
				LOG_ERROR("[F_Get_pAdapter1_by_LUID]没有找到对应的LUID, 此处调用不应该出错", m_实例路径, __func__);
				return;
			}

			// 2.获取DESC
			hr = pIDXGIAdapter1->GetDesc1(&m_Adapter_Desc1);
			if (FAILED(hr)) {
				LOG_ERROR("[IDXGIAdapter1::GetDesc1]发生未知错误, 请检查代码", m_实例路径, __func__, hr);
				return;
			}

			UINT Output_idx = 0;
			winrt::com_ptr<::IDXGIOutput> cpIDXGIOutput;
			DXGI_OUTPUT_DESC Output_Desc;
			while (true) {
				cpIDXGIOutput = nullptr;

				hr = pIDXGIAdapter1->EnumOutputs(Output_idx, cpIDXGIOutput.put());
				if (FAILED(hr)) {
					// 没有找到适配器
					if (hr == DXGI_ERROR_NOT_FOUND) {
						LOG_DEBUG(std::format("查找到{}个[IDXGIOutput]", Output_idx), m_实例路径, __func__);
						break;
					}
					// 发生其他错误
					else {
						LOG_ERROR("[IDXGIFactory1::EnumOutputs]发生未知错误, 请检查代码", m_实例路径, __func__, hr);
						return;
					}
				}
				

				winrt::com_ptr<IDXGIOutput1> cpIDXGIOutput1 = cpIDXGIOutput.try_as<IDXGIOutput1>();
				if (cpIDXGIOutput1 == nullptr) {
					LOG_ERROR("[IDXGIOutput->IDXGIOutput1]发生未知错误, 请检查代码", m_实例路径, __func__, hr);
					return;
				}

				// 2.获取DESC
				hr = cpIDXGIOutput1->GetDesc(&Output_Desc);
				if (FAILED(hr)) {
					LOG_ERROR("[IDXGIOutput1::GetDesc1]发生未知错误, 请检查代码", m_实例路径, __func__, hr);
					return;
				}
				
				
				uint64_t HMonitor = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Output_Desc.Monitor));

				LOG_DEBUG(std::format("查找到[IDXGIOutput1] HMONITOR = {}", HMonitor), m_实例路径, __func__);
				m_umap_HMonitor_to_cpIDXGIOutput1.insert({ HMonitor ,std::move(cpIDXGIOutput1) });
				
				Output_idx++;
			}


			// 特性级别：从高到低尝试
			D3D_FEATURE_LEVEL featureLevels[] = {
				D3D_FEATURE_LEVEL_11_1,
				D3D_FEATURE_LEVEL_11_0,
			};


			UINT flags = 0;
			#ifdef _DEBUG
			flags |= D3D11_CREATE_DEVICE_DEBUG;   // 调试层，发布版去掉
			#endif

			// 注意：已经指定了 Adapter，DriverType 必须是 D3D_DRIVER_TYPE_UNKNOWN
			hr = D3D11CreateDevice(
				pIDXGIAdapter1,          // pAdapter：你通过 LUID 拿到的适配器
				D3D_DRIVER_TYPE_UNKNOWN, // DriverType：★传了 Adapter 就必须用 UNKNOWN
				nullptr,                 // Software：只有 DriverType=SOFTWARE 时才用
				flags,                   // Flags
				featureLevels,           // pFeatureLevels
				ARRAYSIZE(featureLevels),// FeatureLevels 数量
				D3D11_SDK_VERSION,       // SDKVersion
				m_cpID3D11Device.put(),              // ppDevice
				NULL,						// pFeatureLevel（实际拿到的等级）
				m_cpID3D11DeviceContext.put()          // ppImmediateContext
			);

			if (FAILED(hr)) {
				// 错误处理
				LOG_ERROR("[D3D11CreateDevice]发生错误", m_实例路径, __func__);
				return;
			}

			LOG_DEBUG("执行完成", m_实例路径, __func__);
			m_flag_NeedUpdata = false;
			return;
		}


		void C_GraphicsFactory::F_Reset() {
			HRESULT hr = S_OK;
			LOG_DEBUG("开始执行", m_实例路径, __func__);
			// 清除一些资源
			m_cpIDXGIFactory1 = nullptr;
			m_umap_LUID_to_cpAdapter1.clear();

			// 获取工厂
			hr = CreateDXGIFactory1(__uuidof(::IDXGIFactory1), m_cpIDXGIFactory1.put_void());
			if (FAILED(hr)) {
				// 无特殊错误
				LOG_ERROR("[::CreateDXGIFactory1]发生未知错误, 请检查代码", m_实例路径, __func__, hr);
				return;
			}


			UINT															Adapter_idx = 0;
			DXGI_ADAPTER_DESC1												Adapter_Desc1;
			std::vector<uint64_t>											new_vect_LUID;

			while (true) {
				// 1.获取Adapter
				winrt::com_ptr<::IDXGIAdapter1> cpIDXGIAdapter1;
				hr = m_cpIDXGIFactory1->EnumAdapters1(Adapter_idx, cpIDXGIAdapter1.put());
				if (FAILED(hr)) {
					// 没有找到适配器
					if (hr == DXGI_ERROR_NOT_FOUND) {
						// 从 Windows 8 开始,  WARP必定在EnumAdapters中出现, 
						// 因此如果找不到索引为1的适配器, 那说明只有一个WARP,
						if (Adapter_idx == 1) {
							LOG_WARNING("没有找到除[Microsoft Basic Render Driver]之外的适配器, 请确认显卡连接或无头模式", m_实例路径, __func__, hr);
						}
						break;
					}
					// 发生其他错误
					else {
						LOG_ERROR("[IDXGIFactory1::EnumAdapters1]发生未知错误, 请检查代码", m_实例路径, __func__, hr);
						return;
					}
				}


				// 2.获取DESC
				hr = cpIDXGIAdapter1->GetDesc1(&Adapter_Desc1);
				if (FAILED(hr)) {
					LOG_ERROR("[IDXGIAdapter1::GetDesc1]发生未知错误, 请检查代码", m_实例路径, __func__, hr);
					return;
				}

				// 3.拼接LUID
				uint64_t LUID = (static_cast<uint64_t>(Adapter_Desc1.AdapterLuid.HighPart) << 32)
					| static_cast<uint32_t>(Adapter_Desc1.AdapterLuid.LowPart);

				// 4.记录LUID, 此数组下标=idx
				new_vect_LUID.emplace_back(LUID);

				// 5.记录LUID, 将Adapter直接移动保存
				m_umap_LUID_to_cpAdapter1.insert({ LUID, std::move(cpIDXGIAdapter1) });

				LOG_DEBUG(std::format("查找到[IDXGIAdapter1] LUID = {}", LUID), m_实例路径, __func__);

				// 6.递增索引
				++Adapter_idx;
			}




			// 枚举旧LUID数组
			for (uint64_t _luid : m_vect_LUID)
			{
				// 在新数组中进行查找
				if (std::find(new_vect_LUID.begin(), new_vect_LUID.end(), _luid) == new_vect_LUID.end())
					//如果LUID不在新枚举结果中
				{
					m_umap_LUID_to_GraphicDevice.erase(_luid);
				}
			}

			// 枚举新LUID数组
			for (uint64_t _luid : new_vect_LUID)
			{
				// 在旧LUID-GraphicDevice中查找LUID
				if (auto it = m_umap_LUID_to_GraphicDevice.find(_luid); it != m_umap_LUID_to_GraphicDevice.end())
				{
					// 查找成功, 通知更新
					it->second->F_SetNeedUpdate();
				}
				else
				{
					// 查找失败, 新建实例, 然后更新, 最后移入字典保存
					m_umap_LUID_to_GraphicDevice.insert({ _luid, std::make_shared<C_GraphicDevice>(_luid, m_实例路径) });
				}
			}

			// 以下开始对类变量执行修改
			m_vect_LUID = std::move(new_vect_LUID);

			m_flag_NeedUpdata = false;

			LOG_DEBUG("执行完成", m_实例路径, __func__);
			return;
		}
	}
}