// Code.h by C++20
#pragma once
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <format> // std::format
#include <functional>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <Windows.h>


#include <d3d11.h>
#include <d3d11_1.h>
#include <dxgi.h>
#include <dxgi1_2.h>

// 导入互操作
#include <Windows.Graphics.Capture.Interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
// 导入ABI层
#include <windows.graphics.capture.h>
#include <windows.graphics.directx.h>
#include <windows.graphics.directx.direct3d11.h>
// 导入rt
#include <winrt/windows.graphics.capture.h>
#include <winrt/windows.graphics.directx.h>
#include <winrt/windows.graphics.directx.direct3d11.h>



namespace WRT_WGC = winrt::Windows::Graphics::Capture;
namespace WRT_WGDD = winrt::Windows::Graphics::DirectX::Direct3D11;


namespace ABI_WGC = ABI::Windows::Graphics::Capture;
namespace ABI_WGD = ABI::Windows::Graphics::DirectX;
namespace ABI_WGDD = ABI::Windows::Graphics::DirectX::Direct3D11;







// 声明包内全局变量
namespace WinCap {
	static std::string G_PackName = "WinCap.dll";
}





namespace BaseClassModule {
	class BS_General {
	protected:
		std::string m_实例名称;
		std::string m_实例路径;
		BS_General(std::string in_实例名称, std::string in_父实例路径);

	public:
		virtual ~BS_General();
	}; // class G_通用基类




	class BS_Singleton : public BS_General {
	protected:
		// 基类删除拷贝与移动, 使派生类也不可拷贝
		BS_Singleton(const BS_Singleton&) = delete;
		BS_Singleton(BS_Singleton&&) = delete;
		BS_Singleton& operator=(const BS_Singleton&) = delete;
		BS_Singleton& operator=(BS_Singleton&&) = delete;
		

		// 用默认名称/路径构造（名称取派生类类名）
		BS_Singleton(std::string in_实例名称) :
			BS_General(std::move(in_实例名称), WinCap::G_PackName)
		{
			// 不做额外
		}

	public:
		// 虚构析
		~BS_Singleton() override {};
	};

}


#pragma region 日志相关
namespace LogModule {
	// 定义日志回调的C函数类型
	using LOG_FORWARD_CALLBACK = void(*)(int level, const char* message, LONG hr);



	class C_LogManager{
	private:
		std::string									m_InstanceName;
		std::string									m_InstancePathName;
		std::atomic<LOG_FORWARD_CALLBACK>			m_ForwardCallback{ nullptr };
		std::atomic<UINT>							m_LogFilterLevel{ 0 };// 最低日志[0:DEBUG, 1:INFO, 2:WARNING, 3:ERROR, 4:CRRICAL, 5:关闭日志]
		std::mutex									m_mutex;
		const long long								m_UTC_Offset_us = std::chrono::current_zone()->get_info(std::chrono::system_clock::now()).offset.count() * 1000000LL;
		static constexpr UINT						m_MaxLogLevel = 5;

	private:
		void F_Send_Log(
			UINT c_LogLevel,
			const std::string& c_LogLevelName,
			const std::string& c_Message,
			const std::string& c_SenderInstancePath,
			const std::string& c_CallFunctionName,
			const HRESULT& c_HRESULT
		) {
			// 获取转发回调
			LOG_FORWARD_CALLBACK cb = m_ForwardCallback.load(std::memory_order_acquire);

			// 如果有回调则发送日志
			if (cb) {
				cb(
					static_cast<int>(c_LogLevel),
					std::format("<{}> [{}|0x{:X}]: {}",
						c_SenderInstancePath,
						c_CallFunctionName,
						c_HRESULT,
						c_Message
					).c_str(),
					c_HRESULT
				);
				return;
			}


			// 获取本机时间,然后加上时区偏移计算本地时间
			const long long localtime_us =
				std::chrono::duration_cast<std::chrono::microseconds>(
					std::chrono::system_clock::now().time_since_epoch()
				).count() + m_UTC_Offset_us;

			// 拆分微秒
			long long	secs = localtime_us / 1000000;	// 获取秒
			int			us = static_cast<int>(localtime_us % 1000000);  //获取微秒

			// 如果微秒为负，则加 1000000 使其变为正数，同时秒数减 1
			if (us < 0) {
				us += 1000000;
				secs -= 1;
			}

			// 格式化秒数
			std::tm tm{};
			time_t t = static_cast<time_t>(secs);
			gmtime_s(&tm, &t);

			// 初始化日志缓冲区
			char buf[1024];
			int n = std::snprintf(buf, sizeof(buf),
				"%04d-%02d-%02d %02d:%02d:%02d.%06d | %-8s | <%s> [%s|0x%X]: %s\n",
				tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
				tm.tm_hour, tm.tm_min, tm.tm_sec,
				us,
				c_LogLevelName.c_str(), c_SenderInstancePath.c_str(), c_CallFunctionName.c_str(),
				static_cast<unsigned>(c_HRESULT), c_Message.c_str()
			);

			// 发送
			std::lock_guard<std::mutex> lock(m_mutex);
			std::fwrite(buf, 1, static_cast<size_t>(n < (int)sizeof(buf) ? n : (int)sizeof(buf)), stdout);
		}

		// 私有化构建
		C_LogManager() {
			m_InstanceName = "LogModule(Sing)";
			m_InstancePathName = std::format("{}|{}", WinCap::G_PackName, m_InstanceName);
			// 更改控制台编码
			#ifdef _WIN32
			SetConsoleOutputCP(CP_UTF8);
			#endif

			F_debug(std::format("[{}]实例创建, Point=0x{:016X}", m_InstanceName, reinterpret_cast<uintptr_t>(this)), m_InstancePathName, __func__);
		}

		// 禁止拷贝和赋值
		C_LogManager(const C_LogManager&) = delete;
		C_LogManager& operator=(const C_LogManager&) = delete;



	public:

		static C_LogManager& F_Get_Instance() {
			static C_LogManager instance;
			return instance;
		}

		~C_LogManager() {
			F_debug(std::format("[{}]实例析构, Point=0x{:016X}", m_InstanceName, reinterpret_cast<uintptr_t>(this)), m_InstancePathName, __func__);
		}

		bool F_Set_callback(LOG_FORWARD_CALLBACK c_New_Callback) {
			m_ForwardCallback.store(c_New_Callback, std::memory_order_release);
			return true;
		}

		bool F_Set_loglevel(UINT c_New_LogLevel) {
			if (c_New_LogLevel > m_MaxLogLevel) return false;
			m_LogFilterLevel.store(static_cast<UINT>(c_New_LogLevel), std::memory_order_relaxed);
			return true;
		}

		#pragma region 日志方法包装
		void F_debug(const std::string& c_Message, const std::string& c_SenderInstancePath = "UnknowInstance", const std::string& c_CallFunctionName = "UnknowFunction", const HRESULT& c_HRESULT = S_OK) {
			if (0 < m_LogFilterLevel) return;
			F_Send_Log(0, "DEBUG", c_Message, c_SenderInstancePath, c_CallFunctionName, c_HRESULT);
		}

		void F_info(const std::string& c_Message, const std::string& c_SenderInstancePath = "UnknowInstance", const std::string& c_CallFunctionName = "UnknowFunction", const HRESULT& c_HRESULT = S_OK) {
			if (1 < m_LogFilterLevel) return;
			F_Send_Log(1, "INFO", c_Message, c_SenderInstancePath, c_CallFunctionName, c_HRESULT);
		}

		void F_warning(const std::string& c_Message, const std::string& c_SenderInstancePath = "UnknowInstance", const std::string& c_CallFunctionName = "UnknowFunction", const HRESULT& c_HRESULT = S_OK) {
			if (2 < m_LogFilterLevel) return;
			F_Send_Log(2, "WARNING", c_Message, c_SenderInstancePath, c_CallFunctionName, c_HRESULT);
		}

		void F_error(const std::string& c_Message, const std::string& c_SenderInstancePath = "UnknowInstance", const std::string& c_CallFunctionName = "UnknowFunction", const HRESULT& c_HRESULT = S_OK) {
			if (3 < m_LogFilterLevel) return;
			F_Send_Log(3, "ERROR", c_Message, c_SenderInstancePath, c_CallFunctionName, c_HRESULT);
		}

		void F_critical(const std::string& c_Message, const std::string& c_SenderInstancePath = "UnknowInstance", const std::string& c_CallFunctionName = "UnknowFunction", const HRESULT& c_HRESULT = S_OK) {
			if (4 < m_LogFilterLevel) return;
			F_Send_Log(4, "CRITICAL", c_Message, c_SenderInstancePath, c_CallFunctionName, c_HRESULT);
		}
		#pragma endregion

	};

}

// 定义日志宏
#define LOG_DEBUG(msg, ...)     LogModule::C_LogManager::F_Get_Instance().F_debug	(msg, ##__VA_ARGS__)
#define LOG_INFO(msg, ...)      LogModule::C_LogManager::F_Get_Instance().F_info	(msg, ##__VA_ARGS__)
#define LOG_WARNING(msg, ...)   LogModule::C_LogManager::F_Get_Instance().F_warning	(msg, ##__VA_ARGS__)
#define LOG_ERROR(msg, ...)     LogModule::C_LogManager::F_Get_Instance().F_error	(msg, ##__VA_ARGS__)
#define LOG_CRITICAL(msg, ...)  LogModule::C_LogManager::F_Get_Instance().F_critical(msg, ##__VA_ARGS__)
#pragma endregion

															
		
namespace TaskQueue {
	class C_SingleThreadedTaskQueue : public BaseClassModule::BS_General {

	private:
		std::queue<std::function<void()>>	m_tasks;
		mutable std::mutex					m_mutex;
		std::condition_variable				m_cv;
		std::thread							m_WorkThread;
		bool								m_flag_stop;

	private:
			
		// 禁止拷贝
		C_SingleThreadedTaskQueue(const C_SingleThreadedTaskQueue&) = delete;
		C_SingleThreadedTaskQueue& operator=(const C_SingleThreadedTaskQueue&) = delete;

		void run() {
		
		}
	public:
		C_SingleThreadedTaskQueue() :
			BS_General("C_SingleThreadedTaskQueue", WinCap::G_PackName)
		{
		}

		// 析构
		~C_SingleThreadedTaskQueue() override {
		
		}



	};


}



namespace WinCap {
	namespace Types {

		enum class E_捕获类型 : int8_t {
			屏幕_WGC = -2,
			屏幕_DDI = -1,
			默认值 = 0,
			窗口_WGC = 1,
		};

	} // namespace Types
	//________________________________________________________________________________________________________



	namespace Function {

	} // namespace Function
	//________________________________________________________________________________________________________


	

	namespace Graphics {
		

		class C_GraphicsBuffer : public BaseClassModule::BS_General {
		private:
			uint8_t m_Buffer_idx;


		public:
			C_GraphicsBuffer(uint8_t in_Buffer_idx, std::string in_父实例路径) :
				BS_General(std::format("GraphicDevice(idx:{})", in_Buffer_idx), in_父实例路径),
				m_Buffer_idx(in_Buffer_idx)
			{

			}


			~C_GraphicsBuffer() override {

			}
		};


		class C_GraphicDevice : public BaseClassModule::BS_General {
		private:

			uint64_t														m_LUID;
			DXGI_ADAPTER_DESC1												m_Adapter_Desc1 = {};
			winrt::com_ptr<::ID3D11Device>									m_cpID3D11Device;
			winrt::com_ptr<::ID3D11DeviceContext>							m_cpID3D11DeviceContext;
			std::unordered_map <uint64_t, winrt::com_ptr<::IDXGIOutput1>>	m_umap_HMonitor_to_cpIDXGIOutput1;


			bool			m_flag_NeedUpdata = true;
			std::mutex		m_mutex;

		public:
			C_GraphicDevice(uint64_t in_LUID, std::string in_父实例路径):
				BS_General(std::format("GraphicDevice(LUID:{})", in_LUID), std::move(in_父实例路径)),
				m_LUID(in_LUID)
			{
				// 此处不允许调用F_Reset
			}

			void F_Reset();

			void F_Release() {
				m_cpID3D11Device = nullptr;
				m_cpID3D11DeviceContext = nullptr;
				m_umap_HMonitor_to_cpIDXGIOutput1.clear();
			}

			~C_GraphicDevice() override {
				F_Release();
			}

			void F_SetNeedUpdate() {
				m_flag_NeedUpdata = true;
			}

			void F_IsNeedUpdate() {
				if (m_flag_NeedUpdata) {
					F_Reset();
				}
			}



			// 此函数用于获取HMONITOR对应的[IDXGIOutput1]接口, 同时nullptr也可判定该显示器是否连接在本Device上
			IDXGIOutput1* F_Find_Output_by_HMonitor(uint64_t in_HMonitor) {
				auto it = m_umap_HMonitor_to_cpIDXGIOutput1.find(in_HMonitor);
				if (it != m_umap_HMonitor_to_cpIDXGIOutput1.end())
					return it->second.get();   // 命中：返回裸指针
				LOG_ERROR(std::format("没有找到[HMOINTOR:{}]对应的[IDXGIOutput11]接口, 此情况不应发生", in_HMonitor), m_实例路径, __func__);
				return nullptr;                // 没命中：返回空
			}
		};


		class C_GraphicsFactory : public BaseClassModule::BS_Singleton {
		private: 
			// 私有化构造
			C_GraphicsFactory() : 
				BS_Singleton("GraphicsFactory(Sing)") 
			{} 

		public: 
			// 获取单例引用
			static C_GraphicsFactory& F_Get_Instance() {
				static C_GraphicsFactory instance; 
				instance.F_IsNeedUpdate();
				return instance;
			} 

		private:
			winrt::com_ptr<::IDXGIFactory1>									m_cpIDXGIFactory1 = nullptr;	// 工厂

			std::mutex														m_mutex;
			std::vector<uint64_t>											m_vect_LUID;						// 按枚举顺序储存LUID
			std::unordered_map <uint64_t, winrt::com_ptr<::IDXGIAdapter1>>	m_umap_LUID_to_cpAdapter1;
			std::unordered_map<uint64_t, std::shared_ptr<C_GraphicDevice>>	m_umap_LUID_to_GraphicDevice;		// 以LUID为键存储[GraphicDevice]实例

			bool			m_flag_NeedUpdata = true;
		public:
			// 重建
			void F_Reset();

			void F_Release() {
				// 清理资源
				m_umap_LUID_to_GraphicDevice.clear();
				m_umap_LUID_to_cpAdapter1.clear();
				m_cpIDXGIFactory1 = nullptr;
			}

			~C_GraphicsFactory() override {
				F_Release();
			}

			void F_SetNeedUpdate() {
				m_flag_NeedUpdata = true;
			}

			void F_IsNeedUpdate() {
				if (m_flag_NeedUpdata) {
					F_Reset();
				}
			}





			// 此函数用于[GraphicDevice]查找自身的[IDXGIAdapter1]接口
			::IDXGIAdapter1* F_Get_pAdapter1_by_LUID(uint64_t in_Luid) {
				auto it = m_umap_LUID_to_cpAdapter1.find(in_Luid);
				if (it != m_umap_LUID_to_cpAdapter1.end())
					return it->second.get();   // 命中：返回裸指针

				LOG_ERROR(std::format("没有找到[LUID:{}]对应的[IDXGIAdapter1]接口, 此情况不应发生", in_Luid), m_实例路径, __func__);
				return nullptr;                // 没命中：返回空
			}

			// 此函数用于对外反查显示器所在的Device使用, 也可以直接获取主显所在
			std::shared_ptr<C_GraphicDevice> F_Find_GraphicDevice_by_hMonitor(uint64_t in_hMonitor = 0) {
				

				if (in_hMonitor == 0) {
					// 传入默认参数：意为获取主显示器所在的适配器, 直接取数组里的首个 LUID
					if (m_vect_LUID.empty()) {
						LOG_DEBUG(std::format("没有[GraphicDevice],", in_hMonitor), m_实例路径, __func__);
						return nullptr;
					}

					uint64_t luid = m_vect_LUID.front();

					LOG_DEBUG(std::format("返回主显示器所在[GraphicDevice], 其LUID = {}",luid), m_实例路径, __func__);
					// 用 LUID 查询字典，返回对应对象
					auto it = m_umap_LUID_to_GraphicDevice.find(luid);
					if (it != m_umap_LUID_to_GraphicDevice.end()) {
						auto spGraphicDevice = it->second;
						spGraphicDevice->F_IsNeedUpdate();
						return spGraphicDevice;
					}
				}

				else {
					for (const auto& [luid, spDevice] : m_umap_LUID_to_GraphicDevice) {
						IDXGIOutput1* pIDXGIOutput1 = spDevice->F_Find_Output_by_HMonitor(in_hMonitor);
						if (pIDXGIOutput1 != nullptr) {
							LOG_DEBUG(std::format("返回显示器[HMONITOR:{}]所在[GraphicDevice], LUID:{}", in_hMonitor,luid), m_实例路径, __func__);
							spDevice->F_IsNeedUpdate();
							return spDevice;
						}
					}
				}
				
			
				LOG_DEBUG(std::format("没有找到显示器[HMONITOR:{}]所在[GraphicDevice],", in_hMonitor), m_实例路径, __func__);
				return nullptr;
		
				


			}
		};


	} // namespace Graphics
	//________________________________________________________________________________________________________




	namespace Capture {
		class C_CaptureMothed_Base : public BaseClassModule::BS_General {
		protected:
			uint64_t m_handle = 0;
			Types::E_捕获类型 m_捕获类型 = Types::E_捕获类型::默认值;
			std::shared_ptr<Graphics::C_GraphicsBuffer> m_spGraphicsBuffer = nullptr;

		public:
			C_CaptureMothed_Base(
				std::string			in_实例名称, 
				std::string			in_父实例路径,
				uint64_t			in_handle, 
				Types::E_捕获类型	in_捕获类型
			):
				BS_General(std::move(in_实例名称), std::move(in_父实例路径)),
				m_handle(in_handle),
				m_捕获类型(in_捕获类型)
			{

			}

			~C_CaptureMothed_Base() override  {

			}

		};

		class C_CaptureMothed_WGC :public C_CaptureMothed_Base {
		private:
			
		public:
			C_CaptureMothed_WGC(
				std::string			in_实例名称,
				std::string			in_父实例路径,
				uint64_t			in_handle,
				Types::E_捕获类型	in_捕获类型
			):
				C_CaptureMothed_Base(in_实例名称, in_父实例路径, in_handle, in_捕获类型)
			{

			}
			~C_CaptureMothed_WGC() {

			}

			HRESULT F_Reset() {

			}


		};


		//===========================================
		// DLL主要操作接口
		//===========================================
		class C_CaptureFactory : public BaseClassModule::BS_Singleton {
		private: 
			// 私有构造
			C_CaptureFactory() : 
				BaseClassModule::BS_Singleton("CaptureFactory(Singleton)")
			{

			} 
			
		
		public:


			static C_CaptureFactory& F_Get_Instance() {
				static C_CaptureFactory instance; 
				return instance;
			} 



			void F_创建捕获(uint64_t in_handle, Types::E_捕获类型 in_CaptureMothed) {

			}
			
			void F_结束捕获(void* in_pCapture) {
			
			}
			
			void F_通知捕获更新(void* in_pCapture) {

			}
			
			void F_获取内存视图(void* in_pCapture) {

			}


			// 构析
			~C_CaptureFactory() override {

			}
		};
	} // namespace Capture
	//________________________________________________________________________________________________________



}// namespace WinCap
//________________________________________________________________________________________________________





#pragma region 导出
// 定义导出宏
#ifdef WINCAPABI_DLL_EXPORTS
#define WINCAPABI_API __declspec(dllexport)
#else
#define WINCAPABI_API __declspec(dllimport)
#endif



WINCAPABI_API void F_PrintTest();

WINCAPABI_API WinCap::Graphics::C_GraphicsFactory& F_GetGraphicsFactory();


WINCAPABI_API void 安全释放DLL资源();

WINCAPABI_API void 测试GraphicDevice更新();
#pragma endregion


