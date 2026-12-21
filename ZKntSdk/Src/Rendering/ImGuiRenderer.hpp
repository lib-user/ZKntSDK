#pragma once

#include "IImGuiRenderer.hpp"
#include "Util/D3DUtils.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <directx/d3d12.h>
#include <dxgi1_5.h>
#include <mutex>
#include <vector>

#include <ResourceUploadBatch.h>

#include <imgui.h>

#include <Glacier/ZEntity.hpp>

class ZCLBlockPlayerCameraInput;
class ZCLUnblockPlayerCameraInput;
class ZCLGetLocalPlayerID;

namespace zknt::rendering {
    class ImGuiRenderer final : public IImGuiRenderer {
      public:
        struct DeferredResource {
            ScopedD3DRef<ID3D12Resource> m_Texture;
            ImGuiTexture m_ImGuiTexture;
        };

        struct FrameContext {
            ScopedD3DRef<ID3D12CommandAllocator> m_CommandAllocator;
            std::atomic<std::uint64_t> m_FenceValue{0};

            std::vector<DeferredResource> m_DeferredResources;
        };

        ImGuiRenderer();
        ~ImGuiRenderer() override;

        ImGuiRenderer(const ImGuiRenderer&) = delete;
        ImGuiRenderer& operator=(const ImGuiRenderer&) = delete;

        // Called from proxy callbacks.
        void SetSwapChain(IDXGISwapChain4* p_SwapChain);
        void SetCommandQueue(ID3D12CommandQueue* p_CommandQueue);
        void OnPresent(IDXGISwapChain4* p_SwapChain);
        void PostPresent(IDXGISwapChain4* p_SwapChain, HRESULT p_PresentResult);
        void OnReset(IDXGISwapChain4* p_SwapChain);
        void PostReset(IDXGISwapChain4* p_SwapChain);

        // Returns {Handled = true, Value = lresult} when ImGui consumes the
        // message (game must not see it). Otherwise {false, 0}; game's
        // original WNDPROC runs.
        struct WndProcResult {
            bool m_Handled;
            LRESULT m_Value;
        };
        WndProcResult OnWndProc(HWND p_Hwnd, UINT p_Msg, WPARAM p_Wparam, LPARAM p_Lparam);

        // IRenderer
        bool IsVisible() const override {
            return m_IsImGuiVisible.load(std::memory_order_acquire);
        }

        void SetFocus(bool p_HasFocus) override {
            m_ImGuiHasFocus.store(p_HasFocus, std::memory_order_release);
        }

        ImGuiContext* GetContext() const override {
            return m_ImGuiContext;
        }

        ImPlotContext* GetImPlotContext() const override {
            return m_ImPlotContext;
        }

        ImGuiMemAllocFunc GetMemAlloc() const override {
            ImGuiMemAllocFunc s_AllocFunc;
            ImGuiMemFreeFunc s_FreeFunc;
            void* s_UserData;
            ImGui::GetAllocatorFunctions(&s_AllocFunc, &s_FreeFunc, &s_UserData);

            return s_AllocFunc;
        }

        ImGuiMemFreeFunc GetMemFree() const override {
            ImGuiMemAllocFunc s_AllocFunc;
            ImGuiMemFreeFunc s_FreeFunc;
            void* s_UserData;
            ImGui::GetAllocatorFunctions(&s_AllocFunc, &s_FreeFunc, &s_UserData);

            return s_FreeFunc;
        }

        void* GetAllocatorUserData() const override {
            ImGuiMemAllocFunc s_AllocFunc;
            ImGuiMemFreeFunc s_FreeFunc;
            void* s_UserData;
            ImGui::GetAllocatorFunctions(&s_AllocFunc, &s_FreeFunc, &s_UserData);

            return s_UserData;
        }

        ImFont* GetLightFont() const override {
            return m_FontLight;
        }

        ImFont* GetRegularFont() const override {
            return m_FontRegular;
        }

        ImFont* GetMediumFont() const override {
            return m_FontMedium;
        }

        ImFont* GetBoldFont() const override {
            return m_FontBold;
        }

        ImFont* GetBlackFont() const override {
            return m_FontBlack;
        }

        bool CreateDDSTextureFromMemory(
            const void* p_Data, size_t p_DataSize, ScopedD3DRef<ID3D12Resource>& p_OutTexture, ImGuiTexture& p_OutImGuiTexture
        );

        bool CreateDDSTextureFromFile(const std::string& p_FilePath, ScopedD3DRef<ID3D12Resource>& p_OutTexture, ImGuiTexture& p_OutImGuiTexture);

        bool CreateWICTextureFromMemory(
            const void* p_Data, size_t p_DataSize, ScopedD3DRef<ID3D12Resource>& p_OutTexture, ImGuiTexture& p_OutImGuiTexture
        );

        bool CreateWICTextureFromFile(const std::string& p_FilePath, ScopedD3DRef<ID3D12Resource>& p_OutTexture, ImGuiTexture& p_OutImGuiTexture);

        bool CreateImGuiTextureSRV(ID3D12Resource* p_Texture, ImGuiTexture& p_OutImGuiTexture);
        void DestroyImGuiTextureSRV(ImGuiTexture& p_Texture);

        void DestroyImGuiTexture(ScopedD3DRef<ID3D12Resource>& p_Texture, ImGuiTexture& p_ImGuiTexture);

      private:
        struct GamepadState {
            float m_LeftX = 0.f;
            float m_LeftY = 0.f;
            float m_RightX = 0.f;
            float m_RightY = 0.f;
            float m_L2 = 0.f;
            float m_R2 = 0.f;
            bool m_Cross = false;
            bool m_Circle = false;
            bool m_Square = false;
            bool m_Triangle = false;
            bool m_L1 = false;
            bool m_R1 = false;
            bool m_L3 = false;
            bool m_R3 = false;
            bool m_DpadUp = false;
            bool m_DpadDown = false;
            bool m_DpadLeft = false;
            bool m_DpadRight = false;
        };

        bool SetupRenderer(IDXGISwapChain4* p_SwapChain);
        void TeardownRenderer();
        void Draw();
        void SetupStyles();
        void WaitForCurrentFrameToFinish() const;

        bool SpawnEntities();
        void CleanupSpawnedEntities();

        void AllocateSRVDescriptor(D3D12_CPU_DESCRIPTOR_HANDLE* p_OutCPUHandle, D3D12_GPU_DESCRIPTOR_HANDLE* p_OutGPUHandle);
        void FreeSRVDescriptor(D3D12_CPU_DESCRIPTOR_HANDLE p_CPUHandle, D3D12_GPU_DESCRIPTOR_HANDLE p_GPUHandle);

        void ReleaseDeferredResources(std::vector<DeferredResource>& p_Resources);

        bool CreateTexture(
            std::function<HRESULT(ScopedD3DRef<ID3D12Device>&, DirectX::ResourceUploadBatch&, ID3D12Resource**)> p_Loader,
            ScopedD3DRef<ID3D12Resource>& p_OutTexture, ImGuiTexture& p_OutImGuiTexture
        );

        // Input plumbing helpers (ported from ZHM's WndProc handler).
        static ImGuiMouseSource GetMouseSourceFromMessageExtraInfo();
        static bool IsVkDown(int p_Vk);
        static void UpdateKeyModifiers(ImGuiIO& p_ImGuiIO);
        void UpdateKeyboardCodePage();
        static ImGuiKey KeyEventToImGuiKey(WPARAM p_Wparam, LPARAM p_Lparam);
        static void AddKeyEvent(ImGuiIO& p_ImGuiIO, ImGuiKey p_Key, bool p_Down, int p_NativeKeycode, int p_NativeScancode = -1);
        void UpdateMouseData(ImGuiIO& p_ImGuiIO);
        void ProcessKeyEventsWorkarounds(ImGuiIO& p_ImGuiIO);

        // DualShock 4 / DualSense / XInput controller support.
        void SetMenuFocus(bool p_HasFocus);
        void RegisterGamepadRawInput();
        bool ProcessRawInput(LPARAM p_Lparam);
        void PollXInputFallback();
        void UpdateGamepadInput(ImGuiIO& p_ImGuiIO);

        static constexpr UINT c_MsgToggleMenuFocus = WM_APP + 0x5A;
        static constexpr UINT c_MsgCloseMenuFocus = WM_APP + 0x5B;

        // Maximum number of SRV (Shader Resource View) descriptors that can
        // be allocated in the global CBV/SRV/UAV descriptor heap.
        static constexpr std::size_t c_MaxSRVDescriptors = 1024;
        // The maximum number of frames that can be buffered for render.
        static constexpr std::size_t c_MaxRenderedFrames = 4;

        bool m_RendererSetup = false;

        ScopedD3DRef<IDXGISwapChain4> m_SwapChain;
        ScopedD3DRef<ID3D12CommandQueue> m_CommandQueue;
        HWND m_Hwnd = nullptr;

        std::uint32_t m_RTVDescriptorSize = 0;
        ScopedD3DRef<ID3D12DescriptorHeap> m_RTVDescriptorHeap;

        ScopedD3DRef<ID3D12DescriptorHeap> m_SRVDescriptorHeap;
        UINT m_SRVDescriptorSize = 0;
        UINT m_NextSRVDescriptorIndex = 0;
        std::vector<UINT> m_FreeSRVDescriptorIndices;

        std::array<FrameContext, c_MaxRenderedFrames> m_FrameContext{};
        std::vector<ScopedD3DRef<ID3D12Resource>> m_BackBuffers;
        ScopedD3DRef<ID3D12GraphicsCommandList> m_CommandList;

        ScopedD3DRef<ID3D12Fence> m_Fence;
        SafeHandle m_FenceEvent;

        std::atomic<std::uint32_t> m_FrameCounter{0};
        std::atomic<std::uint64_t> m_FenceValue{0};

        std::vector<DeferredResource> m_PendingDeferredResources;

        std::int64_t m_Time = 0;
        std::int64_t m_TicksPerSecond = 0;

        ImGuiContext* m_ImGuiContext = nullptr;
        ImPlotContext* m_ImPlotContext = nullptr;

        ImFont* m_FontLight = nullptr;
        ImFont* m_FontRegular = nullptr;
        ImFont* m_FontMedium = nullptr;
        ImFont* m_FontBold = nullptr;
        ImFont* m_FontBlack = nullptr;

        std::atomic<bool> m_ImGuiHasFocus{false};
        std::atomic<bool> m_IsImGuiVisible{true};
        std::atomic<bool> m_UIToggleWarningRequested{false};
        bool m_ShowingUIToggleWarning = false;

        // Input state for WndProc handler.
        HWND m_MouseHwnd = nullptr;
        int m_MouseTrackedArea = 0; // 0: not tracked, 1: client area, 2: non-client area
        int m_MouseButtonsDown = 0;
        UINT32 m_KeyboardCodePage = CP_ACP;

        // Gamepad & virtual mouse state.
        std::mutex m_GamepadMutex;
        GamepadState m_GamepadState{};
        std::atomic<std::uint64_t> m_LastRawGamepadTick{0};
        std::uint64_t m_LastMenuToggleTick = 0;
        bool m_PrevRawMenuCombo = false;
        bool m_PrevXInputMenuCombo = false;

        HANDLE m_LastRawDevice = nullptr;
        std::uint16_t m_LastRawVendorId = 0;
        std::uint16_t m_LastRawProductId = 0;
        bool m_LoggedGamepadDevice = false;

        std::atomic<bool> m_GamepadCursorActive{false};
        std::atomic<bool> m_VirtualMouseNeedsSync{false};
        ImVec2 m_VirtualMousePos{0.f, 0.f};
        POINT m_LastSetCursorPos{-10000, -10000};
        bool m_PrevVirtualLeftClick = false;
        bool m_PrevVirtualRightClick = false;
        bool m_PrevCircleClose = false;
        bool m_PrevDpadUp = false;
        bool m_PrevDpadDown = false;
        bool m_PrevDpadLeft = false;
        bool m_PrevDpadRight = false;

        TEntityRef<ZCLBlockPlayerCameraInput> m_BlockPlayerCameraInput;
        TEntityRef<ZCLUnblockPlayerCameraInput> m_UnblockPlayerCameraInput;
        TEntityRef<ZCLGetLocalPlayerID> m_GetLocalPlayer;
    };
}
