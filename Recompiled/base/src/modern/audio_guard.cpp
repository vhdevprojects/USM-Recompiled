// The game never checks whether DirectSoundCreate8 succeeded: nsdInit (0x0079CE20) dereferences the
// global device pointer (0x00987518) unconditionally. This file replaces the only call of
// DirectSoundCreate8 (0x0081E2E0) and hands out a wrapper which
//  - forwards to the real device while there is one,
//  - behaves like a silent device otherwise (real memory for Lock, positions advance with time).

// The project defines CINTERFACE globally, the C++ declarations of the COM interfaces are needed here.
#undef CINTERFACE

#include "audio_guard.h"

#include "controller_ini.h"

#include <windows.h>

#include <mmsystem.h>

#include <dsound.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <vector>

namespace {

bool g_log = false;
bool g_force_silent = false;
bool g_loss_guard = true;

void audio_log(const char *format, ...)
{
    if (!g_log) {
        return;
    }

    static const std::string path = modern_ini::exe_dir() + "usm_modern_audio.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double now_seconds()
{
    static const double period = []() {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return 1.0 / static_cast<double>(frequency.QuadPart);
    }();

    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) * period;
}

struct critical_section {
    CRITICAL_SECTION cs;

    critical_section() { InitializeCriticalSection(&cs); }
    ~critical_section() { DeleteCriticalSection(&cs); }
    critical_section(const critical_section &) = delete;
    critical_section &operator=(const critical_section &) = delete;
};

struct lock_guard {
    critical_section &section;

    explicit lock_guard(critical_section &a1) : section(a1) { EnterCriticalSection(&section.cs); }
    ~lock_guard() { LeaveCriticalSection(&section.cs); }
    lock_guard(const lock_guard &) = delete;
    lock_guard &operator=(const lock_guard &) = delete;
};

// Failures which mean "the device is gone", in contrast to wrong parameters.
bool is_device_failure(HRESULT hr)
{
    if (SUCCEEDED(hr)) {
        return false;
    }

    switch (static_cast<uint32_t>(hr)) {
    case static_cast<uint32_t>(DSERR_NODRIVER):
    case static_cast<uint32_t>(DSERR_BUFFERLOST):
    case static_cast<uint32_t>(DSERR_UNINITIALIZED):
    case static_cast<uint32_t>(DSERR_GENERIC):
        return true;
    default:
        return HRESULT_FACILITY(hr) == 0x889;  // AUDCLNT_E_*
    }
}

// COM interfaces have no virtual destructor by design, every object is deleted by Release.
#pragma GCC diagnostic ignored "-Wnon-virtual-dtor"

template <typename Interface>
struct com_object : Interface {
    LONG m_refs = 1;

    com_object() = default;
    virtual ~com_object() = default;
    com_object(const com_object &) = delete;
    com_object &operator=(const com_object &) = delete;

    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&m_refs)); }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const LONG refs = InterlockedDecrement(&m_refs);
        if (refs == 0) {
            delete this;
        }

        return static_cast<ULONG>(refs);
    }
};

struct silent_3d_buffer final : com_object<IDirectSound3DBuffer8> {
    DS3DBUFFER m_params{};

    silent_3d_buffer()
    {
        m_params.dwSize = sizeof(m_params);
        m_params.dwInsideConeAngle = DS3D_DEFAULTCONEANGLE;
        m_params.dwOutsideConeAngle = DS3D_DEFAULTCONEANGLE;
        m_params.vConeOrientation.z = 1.0f;
        m_params.flMinDistance = DS3D_DEFAULTMINDISTANCE;
        m_params.flMaxDistance = DS3D_DEFAULTMAXDISTANCE;
        m_params.dwMode = DS3DMODE_NORMAL;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (out == nullptr) {
            return E_POINTER;
        }

        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IDirectSound3DBuffer) {
            AddRef();
            *out = static_cast<IDirectSound3DBuffer *>(this);
            return S_OK;
        }

        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DBUFFER out) override
    {
        if (out == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        *out = m_params;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetConeAngles(LPDWORD inside, LPDWORD outside) override
    {
        *inside = m_params.dwInsideConeAngle;
        *outside = m_params.dwOutsideConeAngle;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetConeOrientation(D3DVECTOR *out) override
    {
        *out = m_params.vConeOrientation;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetConeOutsideVolume(LPLONG out) override
    {
        *out = m_params.lConeOutsideVolume;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetMaxDistance(D3DVALUE *out) override
    {
        *out = m_params.flMaxDistance;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetMinDistance(D3DVALUE *out) override
    {
        *out = m_params.flMinDistance;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetMode(LPDWORD out) override
    {
        *out = m_params.dwMode;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPosition(D3DVECTOR *out) override
    {
        *out = m_params.vPosition;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetVelocity(D3DVECTOR *out) override
    {
        *out = m_params.vVelocity;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DBUFFER in, DWORD) override
    {
        if (in == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        m_params = *in;
        m_params.dwSize = sizeof(m_params);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetConeAngles(DWORD inside, DWORD outside, DWORD) override
    {
        m_params.dwInsideConeAngle = inside;
        m_params.dwOutsideConeAngle = outside;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetConeOrientation(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD) override
    {
        m_params.vConeOrientation.x = x;
        m_params.vConeOrientation.y = y;
        m_params.vConeOrientation.z = z;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetConeOutsideVolume(LONG volume, DWORD) override
    {
        m_params.lConeOutsideVolume = volume;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetMaxDistance(D3DVALUE distance, DWORD) override
    {
        m_params.flMaxDistance = distance;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetMinDistance(D3DVALUE distance, DWORD) override
    {
        m_params.flMinDistance = distance;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetMode(DWORD mode, DWORD) override
    {
        m_params.dwMode = mode;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD) override
    {
        m_params.vPosition.x = x;
        m_params.vPosition.y = y;
        m_params.vPosition.z = z;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD) override
    {
        m_params.vVelocity.x = x;
        m_params.vVelocity.y = y;
        m_params.vVelocity.z = z;
        return DS_OK;
    }
};

struct silent_3d_listener final : com_object<IDirectSound3DListener8> {
    DS3DLISTENER m_params{};

    silent_3d_listener()
    {
        m_params.dwSize = sizeof(m_params);
        m_params.vOrientFront.z = 1.0f;
        m_params.vOrientTop.y = 1.0f;
        m_params.flDistanceFactor = DS3D_DEFAULTDISTANCEFACTOR;
        m_params.flRolloffFactor = DS3D_DEFAULTROLLOFFFACTOR;
        m_params.flDopplerFactor = DS3D_DEFAULTDOPPLERFACTOR;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (out == nullptr) {
            return E_POINTER;
        }

        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IDirectSound3DListener) {
            AddRef();
            *out = static_cast<IDirectSound3DListener *>(this);
            return S_OK;
        }

        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DLISTENER out) override
    {
        if (out == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        *out = m_params;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetDistanceFactor(D3DVALUE *out) override
    {
        *out = m_params.flDistanceFactor;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetDopplerFactor(D3DVALUE *out) override
    {
        *out = m_params.flDopplerFactor;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetOrientation(D3DVECTOR *front, D3DVECTOR *top) override
    {
        *front = m_params.vOrientFront;
        *top = m_params.vOrientTop;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPosition(D3DVECTOR *out) override
    {
        *out = m_params.vPosition;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetRolloffFactor(D3DVALUE *out) override
    {
        *out = m_params.flRolloffFactor;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetVelocity(D3DVECTOR *out) override
    {
        *out = m_params.vVelocity;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DLISTENER in, DWORD) override
    {
        if (in == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        m_params = *in;
        m_params.dwSize = sizeof(m_params);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetDistanceFactor(D3DVALUE factor, DWORD) override
    {
        m_params.flDistanceFactor = factor;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetDopplerFactor(D3DVALUE factor, DWORD) override
    {
        m_params.flDopplerFactor = factor;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetOrientation(D3DVALUE front_x, D3DVALUE front_y, D3DVALUE front_z, D3DVALUE top_x,
                                             D3DVALUE top_y, D3DVALUE top_z, DWORD) override
    {
        m_params.vOrientFront.x = front_x;
        m_params.vOrientFront.y = front_y;
        m_params.vOrientFront.z = front_z;
        m_params.vOrientTop.x = top_x;
        m_params.vOrientTop.y = top_y;
        m_params.vOrientTop.z = top_z;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD) override
    {
        m_params.vPosition.x = x;
        m_params.vPosition.y = y;
        m_params.vPosition.z = z;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetRolloffFactor(D3DVALUE factor, DWORD) override
    {
        m_params.flRolloffFactor = factor;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD) override
    {
        m_params.vVelocity.x = x;
        m_params.vVelocity.y = y;
        m_params.vVelocity.z = z;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE CommitDeferredSettings() override { return DS_OK; }
};

struct guarded_buffer final : com_object<IDirectSoundBuffer8> {
    critical_section m_section;

    IDirectSoundBuffer *m_real = nullptr;  // null for a silent buffer
    bool m_lost = false;                   // the real buffer no longer works

    DWORD m_flags = 0;
    std::vector<uint8_t> m_memory;  // allocated on demand when there is a real buffer
    DWORD m_size = 0;
    std::vector<uint8_t> m_format;
    DWORD m_default_frequency = 44100;
    DWORD m_block_align = 4;

    DWORD m_frequency = 44100;
    LONG m_volume = 0;
    LONG m_pan = 0;

    bool m_playing = false;
    bool m_looping = false;
    double m_position = 0.0;  // in bytes
    double m_last_time = 0.0;

    // Detection of a real buffer which claims to play but does not advance.
    DWORD m_seen_position = 0;
    double m_seen_since = 0.0;
    int m_seen_count = 0;

    guarded_buffer(IDirectSoundBuffer *real, const DSBUFFERDESC &desc) : m_real(real), m_flags(desc.dwFlags)
    {
        if (desc.lpwfxFormat != nullptr) {
            store_format(*desc.lpwfxFormat);
        } else {
            WAVEFORMATEX format{};
            format.wFormatTag = WAVE_FORMAT_PCM;
            format.nChannels = 2;
            format.nSamplesPerSec = 44100;
            format.wBitsPerSample = 16;
            format.nBlockAlign = 4;
            format.nAvgBytesPerSec = 44100 * 4;
            store_format(format);
        }

        m_size = desc.dwBufferBytes;
        if (is_primary()) {
            m_size = 0x8000;
        }

        if (m_real == nullptr) {
            ensure_memory();
        }
    }

    ~guarded_buffer() override
    {
        if (m_real != nullptr) {
            m_real->Release();
        }
    }

    bool is_primary() const { return (m_flags & DSBCAPS_PRIMARYBUFFER) != 0; }

    bool use_real() const { return m_real != nullptr && !m_lost; }

    void ensure_memory()
    {
        if (m_memory.size() != m_size) {
            m_memory.assign(m_size, 0);
        }
    }

    void store_format(const WAVEFORMATEX &format)
    {
        size_t size = sizeof(WAVEFORMATEX);
        if (format.wFormatTag == WAVE_FORMAT_PCM) {
            size = sizeof(PCMWAVEFORMAT);  // cbSize may be missing
        } else {
            size += format.cbSize;
        }

        m_format.assign(std::max(size, sizeof(WAVEFORMATEX)), 0);
        std::memcpy(m_format.data(), &format, size);
        m_default_frequency = std::max<DWORD>(format.nSamplesPerSec, 1);
        m_frequency = m_default_frequency;
        m_block_align = std::max<DWORD>(format.nBlockAlign, 1);
    }

    // Updates the simulated play position. Call with the lock held.
    void advance()
    {
        const double now = now_seconds();
        const double elapsed = std::max(0.0, now - m_last_time);
        m_last_time = now;
        if (!m_playing || m_size == 0) {
            return;
        }

        m_position += elapsed * m_frequency * m_block_align;
        if (m_position >= m_size) {
            if (m_looping) {
                const double rounds = static_cast<double>(static_cast<int64_t>(m_position / m_size));
                m_position -= rounds * m_size;
                if (m_position >= m_size) {
                    m_position = 0.0;
                }
            } else {
                m_position = 0.0;
                m_playing = false;
            }
        }
    }

    DWORD simulated_position() const
    {
        const auto position = static_cast<DWORD>(m_position);
        return position - position % m_block_align;
    }

    void device_lost(const char *where, HRESULT hr)
    {
        if (m_lost) {
            return;
        }

        audio_log("Buffer %p: device lost in %s (0x%08lX), silent from now on", static_cast<void *>(this), where, hr);
        m_lost = true;
        m_last_time = now_seconds();
        ensure_memory();
    }

    bool lost_by(const char *where, HRESULT hr)
    {
        if (g_loss_guard && is_device_failure(hr)) {
            device_lost(where, hr);
            return true;
        }

        return false;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (out == nullptr) {
            return E_POINTER;
        }

        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IDirectSoundBuffer ||
            (iid == IID_IDirectSoundBuffer8 && !is_primary())) {
            AddRef();
            *out = static_cast<IDirectSoundBuffer8 *>(this);
            return S_OK;
        }

        if (use_real()) {
            const HRESULT hr = m_real->QueryInterface(iid, out);
            if (SUCCEEDED(hr) || (iid != IID_IDirectSound3DBuffer && iid != IID_IDirectSound3DListener)) {
                return hr;
            }

            audio_log("Buffer %p: 3D interface not available (0x%08lX)", static_cast<void *>(this), hr);
            *out = nullptr;
        }

        // The game uses both without looking at the result.
        if (iid == IID_IDirectSound3DListener && is_primary()) {
            *out = static_cast<IDirectSound3DListener *>(new silent_3d_listener{});
            return S_OK;
        }

        if (iid == IID_IDirectSound3DBuffer && !is_primary()) {
            *out = static_cast<IDirectSound3DBuffer *>(new silent_3d_buffer{});
            return S_OK;
        }

        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE GetCaps(LPDSBCAPS caps) override
    {
        if (caps == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->GetCaps(caps);
            if (!lost_by("GetCaps", hr)) {
                return hr;
            }
        }

        caps->dwFlags = m_flags;
        caps->dwBufferBytes = m_size;
        caps->dwUnlockTransferRate = 0;
        caps->dwPlayCpuOverhead = 0;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetCurrentPosition(LPDWORD play, LPDWORD write) override
    {
        lock_guard guard{m_section};
        if (use_real()) {
            DWORD real_play = 0;
            DWORD real_write = 0;
            const HRESULT hr = m_real->GetCurrentPosition(&real_play, &real_write);
            if (SUCCEEDED(hr)) {
                check_stall(real_play);
                if (!m_lost) {
                    m_position = real_play;
                    if (play != nullptr) {
                        *play = real_play;
                    }

                    if (write != nullptr) {
                        *write = real_write;
                    }

                    return hr;
                }
            } else if (!lost_by("GetCurrentPosition", hr)) {
                return hr;
            }
        }

        advance();
        const DWORD position = simulated_position();
        if (play != nullptr) {
            *play = position;
        }

        if (write != nullptr) {
            DWORD ahead = 0;
            if (m_playing && m_size != 0) {
                ahead = m_frequency / 100 * m_block_align;
                ahead %= m_size;
            }

            *write = m_size != 0 ? (position + ahead) % m_size : 0;
        }

        return DS_OK;
    }

    void check_stall(DWORD position)
    {
        if (!g_loss_guard || !m_playing || !m_looping) {
            m_seen_count = 0;
            return;
        }

        const double now = now_seconds();
        if (m_seen_count == 0 || position != m_seen_position) {
            m_seen_position = position;
            m_seen_since = now;
            m_seen_count = 1;
            return;
        }

        ++m_seen_count;
        if (m_seen_count > 20 && now - m_seen_since > 2.0) {
            m_position = position;
            device_lost("GetCurrentPosition (position stands still)", DS_OK);
        }
    }

    HRESULT STDMETHODCALLTYPE GetFormat(LPWAVEFORMATEX format, DWORD size, LPDWORD written) override
    {
        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->GetFormat(format, size, written);
            if (!lost_by("GetFormat", hr)) {
                return hr;
            }
        }

        if (format == nullptr) {
            if (written == nullptr) {
                return DSERR_INVALIDPARAM;
            }

            *written = static_cast<DWORD>(m_format.size());
            return DS_OK;
        }

        const auto count = std::min<DWORD>(size, static_cast<DWORD>(m_format.size()));
        std::memcpy(format, m_format.data(), count);
        if (written != nullptr) {
            *written = count;
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetVolume(LPLONG volume) override
    {
        if (volume == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->GetVolume(volume);
            if (!lost_by("GetVolume", hr)) {
                return hr;
            }
        }

        *volume = m_volume;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPan(LPLONG pan) override
    {
        if (pan == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->GetPan(pan);
            if (!lost_by("GetPan", hr)) {
                return hr;
            }
        }

        *pan = m_pan;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetFrequency(LPDWORD frequency) override
    {
        if (frequency == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->GetFrequency(frequency);
            if (!lost_by("GetFrequency", hr)) {
                return hr;
            }
        }

        *frequency = m_frequency;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetStatus(LPDWORD status) override
    {
        if (status == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->GetStatus(status);
            if (SUCCEEDED(hr)) {
                if (g_loss_guard && (*status & DSBSTATUS_BUFFERLOST) != 0) {
                    device_lost("GetStatus", hr);
                } else {
                    if ((*status & DSBSTATUS_PLAYING) == 0) {
                        m_playing = false;
                    }

                    return hr;
                }
            } else if (!lost_by("GetStatus", hr)) {
                return hr;
            }
        }

        advance();
        *status = 0;
        if (m_playing) {
            *status = DSBSTATUS_PLAYING | (m_looping ? DSBSTATUS_LOOPING : 0);
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Initialize(LPDIRECTSOUND, LPCDSBUFFERDESC) override { return DSERR_ALREADYINITIALIZED; }

    HRESULT STDMETHODCALLTYPE Lock(DWORD offset, DWORD bytes, LPVOID *ptr1, LPDWORD bytes1, LPVOID *ptr2,
                                   LPDWORD bytes2, DWORD flags) override
    {
        if (ptr1 == nullptr || bytes1 == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->Lock(offset, bytes, ptr1, bytes1, ptr2, bytes2, flags);
            if (!lost_by("Lock", hr)) {
                return hr;
            }
        }

        *ptr1 = nullptr;
        *bytes1 = 0;
        if (ptr2 != nullptr) {
            *ptr2 = nullptr;
        }

        if (bytes2 != nullptr) {
            *bytes2 = 0;
        }

        ensure_memory();
        if ((flags & DSBLOCK_FROMWRITECURSOR) != 0) {
            advance();
            offset = simulated_position();
        }

        if ((flags & DSBLOCK_ENTIREBUFFER) != 0) {
            bytes = m_size;
        }

        if (m_size == 0 || offset >= m_size || bytes == 0 || bytes > m_size) {
            return DSERR_INVALIDPARAM;
        }

        const DWORD first = std::min(bytes, m_size - offset);
        *ptr1 = m_memory.data() + offset;
        *bytes1 = first;
        if (first < bytes && ptr2 != nullptr && bytes2 != nullptr) {
            *ptr2 = m_memory.data();
            *bytes2 = bytes - first;
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Play(DWORD reserved, DWORD priority, DWORD flags) override
    {
        lock_guard guard{m_section};
        advance();
        m_playing = true;
        m_looping = (flags & DSBPLAY_LOOPING) != 0 || is_primary();
        m_seen_count = 0;
        if (use_real()) {
            const HRESULT hr = m_real->Play(reserved, priority, flags);
            if (!lost_by("Play", hr)) {
                if (FAILED(hr)) {
                    m_playing = false;
                }

                return hr;
            }
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD position) override
    {
        lock_guard guard{m_section};
        advance();
        if (use_real()) {
            const HRESULT hr = m_real->SetCurrentPosition(position);
            if (!lost_by("SetCurrentPosition", hr)) {
                if (SUCCEEDED(hr)) {
                    m_position = position;
                    m_seen_count = 0;
                }

                return hr;
            }
        }

        if (m_size != 0 && position >= m_size) {
            return DSERR_INVALIDPARAM;
        }

        m_position = position;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX format) override
    {
        if (format == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        if (!is_primary()) {
            return DSERR_INVALIDCALL;
        }

        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->SetFormat(format);
            if (!lost_by("SetFormat", hr)) {
                return hr;
            }
        }

        store_format(*format);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetVolume(LONG volume) override
    {
        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->SetVolume(volume);
            if (!lost_by("SetVolume", hr)) {
                return hr;
            }
        }

        m_volume = volume;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetPan(LONG pan) override
    {
        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->SetPan(pan);
            if (!lost_by("SetPan", hr)) {
                return hr;
            }
        }

        m_pan = pan;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetFrequency(DWORD frequency) override
    {
        lock_guard guard{m_section};
        advance();
        const DWORD effective = frequency == DSBFREQUENCY_ORIGINAL ? m_default_frequency : frequency;
        if (use_real()) {
            const HRESULT hr = m_real->SetFrequency(frequency);
            if (!lost_by("SetFrequency", hr)) {
                if (SUCCEEDED(hr)) {
                    m_frequency = effective;
                }

                return hr;
            }
        }

        m_frequency = effective;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Stop() override
    {
        lock_guard guard{m_section};
        advance();
        m_playing = false;
        m_seen_count = 0;
        if (use_real()) {
            const HRESULT hr = m_real->Stop();
            if (!lost_by("Stop", hr)) {
                return hr;
            }
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Unlock(LPVOID ptr1, DWORD bytes1, LPVOID ptr2, DWORD bytes2) override
    {
        lock_guard guard{m_section};
        const auto *begin = m_memory.data();
        const auto *pointer = static_cast<const uint8_t *>(ptr1);
        const bool own_memory = begin != nullptr && pointer >= begin && pointer < begin + m_memory.size();
        // A lock taken before the device got lost still belongs to the real buffer.
        if (m_real != nullptr && !own_memory) {
            const HRESULT hr = m_real->Unlock(ptr1, bytes1, ptr2, bytes2);
            if (!m_lost && !lost_by("Unlock", hr)) {
                return hr;
            }
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Restore() override
    {
        lock_guard guard{m_section};
        if (use_real()) {
            const HRESULT hr = m_real->Restore();
            if (!lost_by("Restore", hr)) {
                return hr;
            }
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetFX(DWORD, LPDSEFFECTDESC, LPDWORD) override { return DSERR_CONTROLUNAVAIL; }

    HRESULT STDMETHODCALLTYPE AcquireResources(DWORD, DWORD, LPDWORD) override { return DS_OK; }

    HRESULT STDMETHODCALLTYPE GetObjectInPath(REFGUID, DWORD, REFGUID, LPVOID *out) override
    {
        if (out != nullptr) {
            *out = nullptr;
        }

        return DSERR_OBJECTNOTFOUND;
    }
};

struct guarded_device final : com_object<IDirectSound8> {
    IDirectSound8 *m_real = nullptr;
    DWORD m_speaker_config = DSSPEAKER_STEREO;

    explicit guarded_device(IDirectSound8 *real) : m_real(real) {}

    ~guarded_device() override
    {
        if (m_real != nullptr) {
            m_real->Release();
        }
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (out == nullptr) {
            return E_POINTER;
        }

        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IDirectSound || iid == IID_IDirectSound8) {
            AddRef();
            *out = static_cast<IDirectSound8 *>(this);
            return S_OK;
        }

        return m_real != nullptr ? m_real->QueryInterface(iid, out) : E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC desc, LPLPDIRECTSOUNDBUFFER out,
                                                LPUNKNOWN outer) override
    {
        if (desc == nullptr || out == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        *out = nullptr;

        // The description before DirectX 7 lacks the member guid3DAlgorithm.
        DSBUFFERDESC full{};
        std::memcpy(&full, desc, std::min<size_t>(desc->dwSize, sizeof(full)));

        IDirectSoundBuffer *real = nullptr;
        if (m_real != nullptr) {
            const HRESULT hr = m_real->CreateSoundBuffer(desc, &real, outer);
            if (FAILED(hr) && !(g_loss_guard && is_device_failure(hr))) {
                audio_log("CreateSoundBuffer: 0x%08lX (Flags 0x%lX)", hr, full.dwFlags);
                return hr;
            }

            if (FAILED(hr)) {
                audio_log("CreateSoundBuffer: 0x%08lX, silent substitute", hr);
                real = nullptr;
            }
        }

        if (real == nullptr && (full.dwFlags & DSBCAPS_PRIMARYBUFFER) == 0 && full.dwBufferBytes == 0) {
            return DSERR_INVALIDPARAM;
        }

        auto *buffer = new guarded_buffer{real, full};
        // IDirectSoundBuffer8 extends the table of IDirectSoundBuffer at its end.
        *out = reinterpret_cast<IDirectSoundBuffer *>(static_cast<IDirectSoundBuffer8 *>(buffer));
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS caps) override
    {
        if (caps == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        if (m_real != nullptr) {
            const HRESULT hr = m_real->GetCaps(caps);
            if (SUCCEEDED(hr) || !is_device_failure(hr)) {
                return hr;
            }
        }

        const DWORD size = caps->dwSize;
        if (size < sizeof(DWORD) * 2 || size > 0x1000) {
            return DSERR_INVALIDPARAM;
        }

        std::memset(caps, 0, size);
        caps->dwSize = size;
        caps->dwFlags = DSCAPS_PRIMARYSTEREO | DSCAPS_PRIMARY16BIT | DSCAPS_CONTINUOUSRATE | DSCAPS_SECONDARYSTEREO |
                        DSCAPS_SECONDARYMONO | DSCAPS_SECONDARY16BIT | DSCAPS_SECONDARY8BIT;
        if (size >= sizeof(DSCAPS)) {
            caps->dwMinSecondarySampleRate = DSBFREQUENCY_MIN;
            caps->dwMaxSecondarySampleRate = DSBFREQUENCY_MAX;
            caps->dwPrimaryBuffers = 1;
        }

        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER source, LPLPDIRECTSOUNDBUFFER out) override
    {
        if (source == nullptr || out == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        // Every buffer comes from this device and therefore is a guarded_buffer.
        auto *original = static_cast<guarded_buffer *>(reinterpret_cast<IDirectSoundBuffer8 *>(source));
        *out = nullptr;

        IDirectSoundBuffer *real = nullptr;
        if (m_real != nullptr && original->use_real()) {
            const HRESULT hr = m_real->DuplicateSoundBuffer(original->m_real, &real);
            if (FAILED(hr) && !(g_loss_guard && is_device_failure(hr))) {
                return hr;
            }

            if (FAILED(hr)) {
                real = nullptr;
            }
        }

        DSBUFFERDESC desc{};
        desc.dwSize = sizeof(desc);
        desc.dwFlags = original->m_flags;
        desc.dwBufferBytes = original->m_size;
        desc.lpwfxFormat = reinterpret_cast<WAVEFORMATEX *>(original->m_format.data());
        auto *buffer = new guarded_buffer{real, desc};
        if (real == nullptr && original->m_memory.size() == buffer->m_memory.size()) {
            buffer->m_memory = original->m_memory;
        }

        *out = reinterpret_cast<IDirectSoundBuffer *>(static_cast<IDirectSoundBuffer8 *>(buffer));
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND window, DWORD level) override
    {
        return m_real != nullptr ? m_real->SetCooperativeLevel(window, level) : DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Compact() override { return m_real != nullptr ? m_real->Compact() : DS_OK; }

    HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD config) override
    {
        if (config == nullptr) {
            return DSERR_INVALIDPARAM;
        }

        if (m_real != nullptr) {
            return m_real->GetSpeakerConfig(config);
        }

        *config = m_speaker_config;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetSpeakerConfig(DWORD config) override
    {
        if (m_real != nullptr) {
            return m_real->SetSpeakerConfig(config);
        }

        m_speaker_config = config;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Initialize(LPCGUID) override { return DSERR_ALREADYINITIALIZED; }

    HRESULT STDMETHODCALLTYPE VerifyCertification(LPDWORD certified) override
    {
        if (m_real != nullptr) {
            return m_real->VerifyCertification(certified);
        }

        if (certified != nullptr) {
            *certified = DS_CERTIFIED;
        }

        return DS_OK;
    }
};

HRESULT WINAPI guarded_DirectSoundCreate8(LPCGUID guid, LPDIRECTSOUND8 *out, LPUNKNOWN outer)
{
    if (out == nullptr) {
        return DSERR_INVALIDPARAM;
    }

    *out = nullptr;

    IDirectSound8 *real = nullptr;
    HRESULT hr = DSERR_NODRIVER;
    if (!g_force_silent) {
        hr = DirectSoundCreate8(guid, &real, outer);
        if (FAILED(hr)) {
            real = nullptr;
        }
    }

    if (real != nullptr && !g_loss_guard) {
        audio_log("audio device found, passed through unchanged");
        *out = real;
        return hr;
    }

    audio_log(real != nullptr ? "audio device found, monitored" : "no audio device (0x%08lX, ForceSilent=%d): silent",
              hr,
              static_cast<int>(g_force_silent));
    *out = new guarded_device{real};
    return DS_OK;
}

}  // namespace

void audio_guard_patch()
{
    static constexpr auto *SECTION = "Audio";
    g_log = modern_ini::get_int(SECTION, "Log", 0) != 0;

    if (modern_ini::get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }

    g_force_silent = modern_ini::get_int(SECTION, "ForceSilent", 0) != 0;
    g_loss_guard = modern_ini::get_int(SECTION, "DeviceLossGuard", 1) != 0;

    // call DirectSoundCreate8 in create_sound_ifc (0x0081E2D0)
    static constexpr unsigned long CALL_SITE = 0x0081E2E0;
    static constexpr unsigned char EXPECTED[]{0xE8, 0xDB, 0x60, 0x00, 0x00};
    if (!modern_ini::bytes_match(CALL_SITE, EXPECTED, sizeof(EXPECTED))) {
        audio_log("unexpected bytes at 0x%08lX, audio guard not active", CALL_SITE);
        return;
    }

    const auto target = reinterpret_cast<uintptr_t>(&guarded_DirectSoundCreate8);
    const auto relative = static_cast<uint32_t>(target - CALL_SITE - 5);
    std::memcpy(reinterpret_cast<void *>(CALL_SITE + 1), &relative, sizeof(relative));
}
