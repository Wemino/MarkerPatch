#pragma once

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <algorithm>
#include <cwctype>
#include <string>

namespace FootstepCapture
{
	class Speaker
	{
		Microsoft::WRL::ComPtr<IAudioClient> client;
		Microsoft::WRL::ComPtr<IAudioRenderClient> render;
		UINT32 capacity = 0;
		bool started = false;

		HRESULT OpenEndpoint(IMMDevice* endpoint, REFERENCE_TIME duration)
		{
			HRESULT hr = endpoint->Activate(__uuidof(IAudioClient), CLSCTX_INPROC_SERVER,
				nullptr, reinterpret_cast<void**>(client.GetAddressOf()));
			if (FAILED(hr)) return hr;
			WAVEFORMATEX* mix = nullptr;
			hr = client->GetMixFormat(&mix);
			if (FAILED(hr)) return hr;
			channels = mix->nChannels;
			WAVEFORMATEXTENSIBLE format{};
			if (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
				mix->cbSize >= sizeof(format) - sizeof(WAVEFORMATEX))
				format.dwChannelMask = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->dwChannelMask;
			CoTaskMemFree(mix);
			if (channels != 1 && channels != 2 && channels != 4) return AUDCLNT_E_UNSUPPORTED_FORMAT;
			if (!format.dwChannelMask)
				format.dwChannelMask = channels == 4 ? KSAUDIO_SPEAKER_QUAD :
					(channels == 2 ? KSAUDIO_SPEAKER_STEREO : KSAUDIO_SPEAKER_MONO);
			format.Format = {WAVE_FORMAT_EXTENSIBLE, WORD(channels), 44100, DWORD(44100 * channels * 2),
				WORD(channels * 2), 16, sizeof(format) - sizeof(WAVEFORMATEX)};
			format.Samples.wValidBitsPerSample = 16;
			format.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
			hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
				AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
				duration, 0, &format.Format, nullptr);
			if (FAILED(hr)) return hr;
			hr = client->GetBufferSize(&capacity);
			if (FAILED(hr)) return hr;
			return client->GetService(IID_PPV_ARGS(&render));
		}

	public:
		int channels = 0;

		Speaker() = default;
		Speaker(const Speaker&) = delete;
		Speaker& operator=(const Speaker&) = delete;
		~Speaker() { Close(); }
		explicit operator bool() const { return render != nullptr; }

		void Close()
		{
			if (started) client->Stop();
			started = false;
			render.Reset();
			client.Reset();
		}

		HRESULT Open(REFERENCE_TIME duration)
		{
			using Microsoft::WRL::ComPtr;
			ComPtr<IMMDeviceEnumerator> enumerator;
			HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
				CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&enumerator));
			if (FAILED(hr)) return hr;
			ComPtr<IMMDeviceCollection> devices;
			hr = enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices);
			if (FAILED(hr)) return hr;
			UINT count = 0;
			hr = devices->GetCount(&count);
			if (FAILED(hr)) return hr;
			HRESULT openResult = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
			for (UINT i = 0; i < count; ++i)
			{
				ComPtr<IMMDevice> endpoint;
				ComPtr<IPropertyStore> properties;
				if (FAILED(devices->Item(i, &endpoint)) ||
					FAILED(endpoint->OpenPropertyStore(STGM_READ, &properties))) continue;
				PROPVARIANT name{};
				std::wstring label;
				if (SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &name)) &&
					name.vt == VT_LPWSTR && name.pwszVal) label = name.pwszVal;
				PropVariantClear(&name);
				std::transform(label.begin(), label.end(), label.begin(),
					[](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
				if (label.find(L"dualsense") == std::wstring::npos &&
					label.find(L"wireless controller") == std::wstring::npos &&
					label.find(L"无线控制器") == std::wstring::npos &&
					label.find(L"无线手柄") == std::wstring::npos) continue;
				openResult = OpenEndpoint(endpoint.Get(), duration);
				if (SUCCEEDED(openResult)) return openResult;
				Close();
			}
			return openResult;
		}

		HRESULT Write(const short* samples, UINT32 frames)
		{
			UINT32 pending = 0;
			HRESULT hr = client->GetCurrentPadding(&pending);
			if (FAILED(hr)) return hr;
			if (frames > capacity - pending) return AUDCLNT_E_BUFFER_TOO_LARGE;
			BYTE* buffer = nullptr;
			hr = render->GetBuffer(frames, &buffer);
			if (FAILED(hr)) return hr;
			std::copy_n(samples, frames * channels, reinterpret_cast<short*>(buffer));
			hr = render->ReleaseBuffer(frames, 0);
			if (FAILED(hr) || started) return hr;
			hr = client->Start();
			started = SUCCEEDED(hr);
			return hr;
		}
	};
}
