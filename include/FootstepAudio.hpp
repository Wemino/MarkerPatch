#pragma once

#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <mmdeviceapi.h>
#include <wrl/implements.h>
#include <algorithm>
#include <atomic>
#include "ControllerSpeaker.hpp"
#include <string>
#include <vector>
#include <memory>
#include "../footstep-feedback.h"

namespace FootstepCapture
{
	using Microsoft::WRL::ComPtr;

	inline std::atomic<ULONGLONG> latest{0};
	inline std::atomic<ULONGLONG> gait{0};
	inline std::atomic<DWORD> lastImpact{0};
	inline std::atomic<bool> speakerEnabled{false};
	inline bool eventRumble = false;

	class Activation final : public Microsoft::WRL::RuntimeClass<
		Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
		IActivateAudioInterfaceCompletionHandler, Microsoft::WRL::FtmBase>
	{
	public:
		HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		~Activation() { if (done) CloseHandle(done); }
		IFACEMETHODIMP ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override
		{
			SetEvent(done);
			return S_OK;
		}
	};

	inline void Capture()
	{
		auto callback = Microsoft::WRL::Make<Activation>();
		if (!callback || !callback->done) return;
		AUDIOCLIENT_ACTIVATION_PARAMS parameters{};
		parameters.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
		parameters.ProcessLoopbackParams.TargetProcessId = GetCurrentProcessId();
		parameters.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
		PROPVARIANT activation{};
		activation.vt = VT_BLOB;
		activation.blob.cbSize = sizeof(parameters);
		activation.blob.pBlobData = reinterpret_cast<BYTE*>(&parameters);
		ComPtr<IActivateAudioInterfaceAsyncOperation> operation;
		if (FAILED(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
			__uuidof(IAudioClient), &activation, callback.Get(), &operation)) ||
			WaitForSingleObject(callback->done, 5000) != WAIT_OBJECT_0)
			return;

		HRESULT result = E_FAIL;
		ComPtr<IUnknown> activated;
		ComPtr<IAudioClient> client;
		if (FAILED(operation->GetActivateResult(&result, &activated)) ||
			FAILED(result) || !activated || FAILED(activated.As(&client)))
			return;

		// Process loopback accepts this PCM format without needing an output endpoint.
		WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, 44100, 176400, 4, 16, 0};
		const std::unique_ptr<void, decltype(&CloseHandle)> samplesReady(
			CreateEventW(nullptr, FALSE, FALSE, nullptr), CloseHandle);
		ComPtr<IAudioCaptureClient> capture;
		if (!samplesReady || FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
			AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
			AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 0, 0, &format, nullptr)) ||
			FAILED(client->SetEventHandle(samplesReady.get())) ||
			FAILED(client->GetService(IID_PPV_ARGS(&capture))) || FAILED(client->Start()))
			return;

		FootstepAudioMeter meter;
		Speaker speaker;
		DWORD lastOpen = GetTickCount() - 2000;
		DWORD lastStep = GetTickCount() - 400;
		unsigned played = 4410;
		float low = 0;
		std::vector<short> clip;
		UINT32 frames = 0;
		while (SUCCEEDED(capture->GetNextPacketSize(&frames)))
		{
			if (!frames)
			{
				if (WaitForSingleObject(samplesReady.get(), INFINITE) != WAIT_OBJECT_0) break;
				continue;
			}
			BYTE* data = nullptr;
			DWORD flags = 0;
			if (FAILED(capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr))) break;
			if (frames)
			{
				if (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) meter = {};
				const auto* samples = (flags & AUDCLNT_BUFFERFLAGS_SILENT) ? nullptr :
					reinterpret_cast<const short*>(data);
				bool onset = false;
				const auto sound = meter.measure(samples, frames, onset);
				const auto now = GetTickCount();
				latest.store((ULONGLONG(now) << 32) | (WORD(sound.treble) << 8) | sound.bass);
				const auto movement = gait.load();
				const auto action = static_cast<Footstep>(BYTE(movement));
				DWORD foreground = 0;
				GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
				const DWORD impact = lastImpact.load();
				const bool walking = speakerEnabled.load() && action != Footstep::None &&
					now - DWORD(movement >> 32) < 250 && foreground == GetCurrentProcessId() &&
					(!impact || now - impact >= 360);
				if (!walking)
				{
					played = 4410;
				}
				else if (onset && now - lastStep >= (action == Footstep::Run ? 210u : 320u))
				{
					if (!speaker && now - lastOpen >= 2000)
					{
						lastOpen = now;
						speaker.Open(2000000);
					}
					if (speaker)
					{
						lastStep = now;
						played = 0;
						low = 0;
					}
				}
				if (speaker && played < 4410)
				{
					const unsigned count = std::min<unsigned>(frames, 4410 - played);
					const int channels = speaker.channels;
					clip.assign(count * channels, 0);
					for (unsigned i = 0; i < count; ++i, ++played)
					{
						const float mono = samples ? (samples[i * 2] + samples[i * 2 + 1]) * 0.5f : 0;
						low += 0.035f * (mono - low);
						const float fade = std::min({1.0f, played / 180.0f, (4410 - played) / 950.0f});
						const float gain = action == Footstep::Run ? 0.75f : 0.55f;
						const auto sample = short(std::clamp((mono - low) * fade * gain, -32768.0f, 32767.0f));
						clip[i * channels] = sample;
						if (channels > 1) clip[i * channels + 1] = sample;
					}
					if (FAILED(speaker.Write(clip.data(), count)))
					{
						speaker.Close();
						played = 4410;
					}
				}
			}
			if (FAILED(capture->ReleaseBuffer(frames))) break;
		}
		client->Stop();
		latest.store(0);
	}

	inline DWORD WINAPI CaptureThread(void*)
	{
		if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
		{
			Capture();
			CoUninitialize();
		}
		return 0;
	}

	inline void Start()
	{
		static const bool started = [] {
			HMODULE module = nullptr;
			// The capture worker lives for the game session.
			if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
				reinterpret_cast<LPCWSTR>(&latest), &module)) return false;
			HANDLE thread = CreateThread(nullptr, 0, CaptureThread, nullptr, 0, nullptr);
			if (!thread) return false;
			CloseHandle(thread);
			return true;
		}();
		(void)started;
	}
}
