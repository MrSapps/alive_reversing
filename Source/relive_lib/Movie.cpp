#include "data_conversion/guid.hpp"
#include "stdafx.h"
#include "Movie.hpp"
#include "MovieFrameSync.hpp"
#include "Function.hpp"
#include "Psx.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../AliveLibAE/Text.hpp"
#include "../AliveLibAE/MainMenu.hpp"
#include "Sound/Midi.hpp"
#include "Sound/PsxSoundEngine.hpp"
#include "Sys.hpp"
#include "Sound/SDLSoundSystem.hpp"
#include "Sound/Midi.hpp"
#include "../AliveLibAE/GameAutoPlayer.hpp"
#include "GameObjects/ScreenManager.hpp"
#include "Renderer/IRenderer.hpp"
#include "data_conversion/rgb_conversion.hpp"
#include "data_conversion/file_system.hpp"
#include "data_conversion/DDVAe.hpp"
#include "data_conversion/PsxStrDemuxer.hpp"

#include <numeric>
#include <cstring>
#include <deque>
#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <utility>
#include <algorithm>
#include <optional>

#pragma warning(push)
#pragma warning(disable: 4505)
#include "aom/aom_decoder.h"
#include "aom/aomdx.h"
#include "aom/common/webmdec.h"
#include "aom/third_party/libwebm/mkvparser/mkvparser.h"
#include "aom/third_party/libwebm/mkvparser/mkvreader.h"
#pragma warning(pop)

#include <vorbis/codec.h>

// Inputs on the controller that can be used for aborting skippable movies
const u32 MOVIE_SKIPPER_GAMEPAD_INPUTS = (InputCommands::eUnPause_OrConfirm | InputCommands::eBack | InputCommands::ePause);

    struct MkvVideoFrame final
    {
        uint64_t mPtsNs = 0;
        long long mFileOffset = 0;
        std::vector<u8> mPixels;
    };

    struct MkvAudioChunk final
    {
        uint64_t mPtsNs = 0;
        long long mFileOffset = 0;
        std::vector<u8> mBuffer;
    };

    struct MkvEncodedPacket final
    {
        uint64_t mPtsNs = 0;
        long long mFileOffset = 0;
        int mTrackNumber = 0;
        std::vector<u8> mPayload;
    };

    // Decodes Ogg Vorbis packets (demuxed from an A_VORBIS WebM audio track) back to
    // interleaved s16 PCM - the decode-side counterpart of VorbisAudioEncoder in
    // fmv_converter.cpp, which produced those packets in the first place.
    class VorbisAudioDecoder final
    {
    public:
        ~VorbisAudioDecoder()
        {
            Cleanup();
        }

        bool IsReady() const
        {
            return mReady;
        }

        void Reset()
        {
            Cleanup();
        }

        // CodecPrivate for A_VORBIS is the 3 Vorbis header packets (identification, comment,
        // setup) concatenated using Matroska's "Xiph lacing" format - see the encoder side
        // (VorbisAudioEncoder::BuildCodecPrivate in fmv_converter.cpp) for the exact layout
        // this reverses.
        bool Init(const unsigned char* pCodecPrivate, size_t codecPrivateSize)
        {
            Cleanup();

            if (!pCodecPrivate || codecPrivateSize < 1)
            {
                return false;
            }

            size_t offset = 0;
            const u8 numLengths = pCodecPrivate[offset++];
            std::vector<size_t> lengths;
            for (u8 i = 0; i < numLengths; ++i)
            {
                size_t len = 0;
                while (offset < codecPrivateSize && pCodecPrivate[offset] == 255)
                {
                    len += 255;
                    ++offset;
                }
                if (offset >= codecPrivateSize)
                {
                    return false;
                }
                len += pCodecPrivate[offset++];
                lengths.push_back(len);
            }

            size_t totalHeaderBytes = 0;
            for (const size_t len : lengths)
            {
                totalHeaderBytes += len;
            }
            if (offset + totalHeaderBytes > codecPrivateSize)
            {
                return false;
            }

            vorbis_info_init(&mInfo);
            vorbis_comment_init(&mComment);

            size_t packetOffset = offset;
            for (size_t i = 0; i <= lengths.size(); ++i)
            {
                const size_t packetLen = (i < lengths.size()) ? lengths[i] : (codecPrivateSize - packetOffset);
                ogg_packet op = {};
                op.packet = const_cast<unsigned char*>(pCodecPrivate + packetOffset);
                op.bytes = static_cast<long>(packetLen);
                op.b_o_s = (i == 0) ? 1 : 0;
                op.packetno = static_cast<long>(i);
                if (vorbis_synthesis_headerin(&mInfo, &mComment, &op) < 0)
                {
                    vorbis_comment_clear(&mComment);
                    vorbis_info_clear(&mInfo);
                    return false;
                }
                packetOffset += packetLen;
            }

            if (vorbis_synthesis_init(&mDspState, &mInfo) != 0)
            {
                vorbis_comment_clear(&mComment);
                vorbis_info_clear(&mInfo);
                return false;
            }

            vorbis_block_init(&mDspState, &mBlock);
            mReady = true;
            return true;
        }

        // Appends the decoded PCM for one packet to pcmOut (does not clear it first, so the
        // caller can accumulate several packets' worth before consuming).
        bool Decode(const std::vector<u8>& payload, u32 channels, std::vector<u8>& pcmOut)
        {
            if (!mReady || payload.empty())
            {
                return false;
            }

            ogg_packet op = {};
            op.packet = const_cast<unsigned char*>(payload.data());
            op.bytes = static_cast<long>(payload.size());

            if (vorbis_synthesis(&mBlock, &op) != 0)
            {
                return false;
            }

            if (vorbis_synthesis_blockin(&mDspState, &mBlock) != 0)
            {
                return false;
            }

            float** pPcm = nullptr;
            int samples = 0;
            while ((samples = vorbis_synthesis_pcmout(&mDspState, &pPcm)) > 0)
            {
                const size_t writeOffset = pcmOut.size();
                pcmOut.resize(writeOffset + (static_cast<size_t>(samples) * channels * sizeof(s16)));
                s16* pOut = reinterpret_cast<s16*>(pcmOut.data() + writeOffset);
                for (int i = 0; i < samples; ++i)
                {
                    for (u32 ch = 0; ch < channels; ++ch)
                    {
                        float sampleValue = pPcm[ch][i];
                        sampleValue = std::max(-1.0f, std::min(1.0f, sampleValue));
                        pOut[(i * channels) + ch] = static_cast<s16>(sampleValue * 32767.0f);
                    }
                }
                vorbis_synthesis_read(&mDspState, samples);
            }

            return true;
        }

    private:
        void Cleanup()
        {
            if (mReady)
            {
                vorbis_block_clear(&mBlock);
                vorbis_dsp_clear(&mDspState);
                vorbis_comment_clear(&mComment);
                vorbis_info_clear(&mInfo);
                mReady = false;
            }
        }

        vorbis_info mInfo = {};
        vorbis_comment mComment = {};
        vorbis_dsp_state mDspState = {};
        vorbis_block mBlock = {};
        bool mReady = false;
    };

    static constexpr size_t kMaxBufferedVideoFrames = 30;

    template<class T, size_t Capacity>
    class AVQueue final
    {
    public:
        bool TryPush(T& value)
        {
            const size_t writeIndex = mWriteIndex.load(std::memory_order_relaxed);
            const size_t nextWriteIndex = (writeIndex + 1u) % Capacity;
            if (nextWriteIndex == mReadIndex.load(std::memory_order_acquire))
            {
                return false;
            }

            mItems[writeIndex] = std::move(value);
            mWriteIndex.store(nextWriteIndex, std::memory_order_release);
            return true;
        }

        bool TryPop(T& value)
        {
            const size_t readIndex = mReadIndex.load(std::memory_order_relaxed);
            if (readIndex == mWriteIndex.load(std::memory_order_acquire))
            {
                return false;
            }

            value = std::move(mItems[readIndex]);
            mReadIndex.store((readIndex + 1u) % Capacity, std::memory_order_release);
            return true;
        }

        bool TryPeek(T& value) const
        {
            const size_t readIndex = mReadIndex.load(std::memory_order_acquire);
            if (readIndex == mWriteIndex.load(std::memory_order_acquire))
            {
                return false;
            }

            value = mItems[readIndex];
            return true;
        }

        size_t Size() const
        {
            const size_t readIndex = mReadIndex.load(std::memory_order_acquire);
            const size_t writeIndex = mWriteIndex.load(std::memory_order_acquire);
            return (writeIndex + Capacity - readIndex) % Capacity;
        }

        bool Empty() const
        {
            return mReadIndex.load(std::memory_order_acquire) == mWriteIndex.load(std::memory_order_acquire);
        }

    private:
        std::array<T, Capacity> mItems = {};
        std::atomic<size_t> mReadIndex = 0;
        std::atomic<size_t> mWriteIndex = 0;
    };

    static inline void ClampToRGB(s32& value)
    {
        if (value < 0)
        {
            value = 0;
        }
        else if (value > 255)
        {
            value = 255;
        }
    }

    static void ConvertI420ToRGBA(const aom_image_t* pImage, std::vector<u8>& rgbaPixels)
    {
        const u32 width = pImage->d_w;
        const u32 height = pImage->d_h;
        rgbaPixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);

        const u8* yPlane = pImage->planes[AOM_PLANE_Y];
        const u8* uPlane = pImage->planes[AOM_PLANE_U];
        const u8* vPlane = pImage->planes[AOM_PLANE_V];

        const s32 yStride = pImage->stride[AOM_PLANE_Y];
        const s32 uStride = pImage->stride[AOM_PLANE_U];
        const s32 vStride = pImage->stride[AOM_PLANE_V];

        for (u32 y = 0; y < height; ++y)
        {
            for (u32 x = 0; x < width; ++x)
            {
                const s32 yVal = yPlane[y * yStride + x];
                const s32 uVal = uPlane[(y / 2) * uStride + (x / 2)];
                const s32 vVal = vPlane[(y / 2) * vStride + (x / 2)];

                const s32 r = (298 * (yVal - 16) + 409 * (vVal - 128) + 128) >> 8;
                const s32 g = (298 * (yVal - 16) - 100 * (uVal - 128) - 208 * (vVal - 128) + 128) >> 8;
                const s32 b = (298 * (yVal - 16) + 516 * (uVal - 128) + 128) >> 8;

                s32 rr = r;
                s32 gg = g;
                s32 bb = b;
                ClampToRGB(rr);
                ClampToRGB(gg);
                ClampToRGB(bb);

                const size_t dstIndex = (static_cast<size_t>(y) * width + x) * 4u;
                rgbaPixels[dstIndex + 0] = static_cast<u8>(rr);
                rgbaPixels[dstIndex + 1] = static_cast<u8>(gg);
                rgbaPixels[dstIndex + 2] = static_cast<u8>(bb);
                rgbaPixels[dstIndex + 3] = 255;
            }
        }
    }

    // RAII guard for an aom_codec_ctx_t. aom_codec_destroy() is only valid to call on a context
    // that aom_codec_dec_init() actually succeeded on, so Init()/Reset() track that instead of
    // relying on a caller-managed "ready" flag next to a bare aom_codec_ctx_t.
    class AutoAomCodecCtx final
    {
    public:
        ~AutoAomCodecCtx()
        {
            Reset();
        }

        bool Init(aom_codec_iface_t* pIface)
        {
            Reset();
            if (aom_codec_dec_init(&mCtx, pIface, nullptr, 0) != AOM_CODEC_OK)
            {
                return false;
            }
            mInitialized = true;
            return true;
        }

        void Reset()
        {
            if (mInitialized)
            {
                aom_codec_destroy(&mCtx);
                mInitialized = false;
            }
        }

        aom_codec_ctx_t* Get()
        {
            return &mCtx;
        }

    private:
        aom_codec_ctx_t mCtx = {};
        bool mInitialized = false;
    };

    // Where a movie's packets, pictures and sound come from: the HD webm, or one of the game's own
    // movie files. The pipeline asks for packets on one thread and decodes them on others.
    class IMoviePlayer
    {
    public:
        virtual ~IMoviePlayer() = default;

        virtual bool Open(const char_type* pMovieName) = 0;
        // Reads the headers, false if it can't be played
        virtual bool Parse() = 0;
        virtual bool DemuxNext(MkvEncodedPacket& packet) = 0;
        virtual bool DecodeVideo(const MkvEncodedPacket& packet, MkvVideoFrame& frame) = 0;
        virtual bool DecodeAudio(const MkvEncodedPacket& packet, std::vector<u8>& pcmOut) = 0;
        virtual int VideoTrackNumber() const = 0;
        virtual u32 Width() const = 0;
        virtual u32 Height() const = 0;
        virtual bool HasAudio() const = 0;
        virtual u32 AudioSampleRate() const = 0;
        virtual u32 AudioChannels() const = 0;
        virtual u32 AudioBitsPerSample() const = 0;
    };

    class WebmMoviePlayer final : public IMoviePlayer
    {
    public:
        explicit WebmMoviePlayer(FileSystem& fs)
            : mFs(fs)
        {
        }

        ~WebmMoviePlayer()
        {
            Cleanup();
        }

        bool Open(const char_type* pMovieName) override
        {
            Cleanup();

            if (!pMovieName || !*pMovieName)
            {
                return false;
            }

            const std::vector<std::string> candidateNames =
            {
                std::string(pMovieName),
                std::string(pMovieName) + ".webm",
                std::string(pMovieName) + ".mkv",
                std::string(pMovieName) + ".WEBM",
                std::string(pMovieName) + ".MKV",
            };

            for (const auto& candidate : candidateNames)
            {
                if (TryOpenFile(candidate))
                {
                    return true;
                }
            }

            return false;
        }

        bool DemuxNext(MkvEncodedPacket& packet) override
        {
            packet = {};
            if (!mSegment || mParsingComplete)
            {
                return false;
            }

            if (!mCurrentCluster)
            {
                mCurrentCluster = mSegment->GetFirst();
                mCurrentBlockEntry = nullptr;
            }

            auto advanceToNextCluster = [&]() {
                const mkvparser::Cluster* pNextCluster = mSegment->GetNext(mCurrentCluster);
                if (pNextCluster == nullptr || pNextCluster->EOS())
                {
                    LOG_INFO("FMV parser: reached EOS cluster, parsingComplete");
                    mCurrentCluster = nullptr;
                    mCurrentBlockEntry = nullptr;
                    mCurrentFrameIndex = 0;
                    mParsingComplete = true;
                    return false;
                }

                LOG_INFO("FMV parser: cluster advance to %p", static_cast<const void*>(pNextCluster));
                mCurrentCluster = pNextCluster;
                mCurrentBlockEntry = nullptr;
                mCurrentFrameIndex = 0;
                return true;
            };

            while (mCurrentCluster && !mCurrentCluster->EOS())
            {
                for (;;)
                {
                    if (mCurrentBlockEntry == nullptr)
                    {
                        const long status = mCurrentCluster->GetFirst(mCurrentBlockEntry);
                        if (status != 0 || mCurrentBlockEntry == nullptr || mCurrentBlockEntry->EOS())
                        {
                            break;
                        }
                    }
                    else if (mCurrentBlockEntry->GetBlock() && mCurrentFrameIndex >= mCurrentBlockEntry->GetBlock()->GetFrameCount())
                    {
                        const mkvparser::BlockEntry* pNextBlockEntry = nullptr;
                        const long status = mCurrentCluster->GetNext(mCurrentBlockEntry, pNextBlockEntry);
                        if (status != 0 || pNextBlockEntry == nullptr || pNextBlockEntry->EOS())
                        {
                            break;
                        }
                        mCurrentBlockEntry = pNextBlockEntry;
                        mCurrentFrameIndex = 0;
                    }

                    if (mCurrentBlockEntry == nullptr || mCurrentBlockEntry->EOS())
                    {
                        break;
                    }

                    const mkvparser::Block* pBlock = mCurrentBlockEntry->GetBlock();
                    if (!pBlock)
                    {
                        continue;
                    }

                    const mkvparser::Block::Frame& frame = pBlock->GetFrame(mCurrentFrameIndex++);
                    std::vector<u8> payload(static_cast<size_t>(frame.len));
                    if (frame.Read(mReader.get(), payload.data()) != 0)
                    {
                        mParsingComplete = true;
                        return false;
                    }

                    const int trackNumber = static_cast<int>(pBlock->GetTrackNumber());
                    if (trackNumber != mVideoTrackNumber && trackNumber != mAudioTrackNumber)
                    {
                        continue;
                    }

                    packet.mPtsNs = static_cast<u64>(pBlock->GetTime(mCurrentCluster));
                    packet.mFileOffset = frame.pos;
                    packet.mTrackNumber = trackNumber;
                    packet.mPayload = std::move(payload);
                    return true;
                }

                if (!advanceToNextCluster())
                {
                    return false;
                }
            }

            mParsingComplete = true;
            return false;
        }

        bool ParsingComplete() const
        {
            return mParsingComplete;
        }

        int VideoTrackNumber() const override
        {
            return mVideoTrackNumber;
        }

        u32 Width() const override
        {
            return mWidth;
        }

        u32 Height() const override
        {
            return mHeight;
        }

        bool Parse() override
        {
            if (!mSegment)
            {
                return false;
            }

            const mkvparser::Tracks* pTracks = mSegment->GetTracks();
            if (!pTracks)
            {
                return false;
            }

            for (unsigned long i = 0; i < pTracks->GetTracksCount(); ++i)
            {
                const mkvparser::Track* pTrack = pTracks->GetTrackByIndex(i);
                if (!pTrack)
                {
                    continue;
                }

                if (pTrack->GetType() == mkvparser::Track::kVideo)
                {
                    mVideoTrack = static_cast<const mkvparser::VideoTrack*>(pTrack);
                    mVideoTrackNumber = static_cast<int>(pTrack->GetNumber());
                    if (mVideoTrack && mVideoTrack->GetWidth() > 0)
                    {
                        mWidth = static_cast<u32>(mVideoTrack->GetWidth());
                    }
                    if (mVideoTrack && mVideoTrack->GetHeight() > 0)
                    {
                        mHeight = static_cast<u32>(mVideoTrack->GetHeight());
                    }
                }
                else if (pTrack->GetType() == mkvparser::Track::kAudio)
                {
                    mAudioTrack = static_cast<const mkvparser::AudioTrack*>(pTrack);
                    mAudioTrackNumber = static_cast<int>(pTrack->GetNumber());
                    if (mAudioTrack)
                    {
                        mAudioSampleRate = static_cast<u32>(mAudioTrack->GetSamplingRate());
                        mAudioChannels = static_cast<u32>(mAudioTrack->GetChannels());
                        mAudioBitsPerSample = static_cast<u32>(mAudioTrack->GetBitDepth());

                        const char* pCodecId = mAudioTrack->GetCodecId();
                        if (pCodecId && std::strcmp(pCodecId, "A_VORBIS") == 0)
                        {
                            size_t codecPrivateSize = 0;
                            const unsigned char* pCodecPrivate = mAudioTrack->GetCodecPrivate(codecPrivateSize);
                            mIsVorbisAudio = mVorbisDecoder.Init(pCodecPrivate, codecPrivateSize);
                        }
                    }
                }
            }

            if (!mVideoTrack)
            {
                return false;
            }

            // A "video freezes then drops a big backlog at once" report traced back to this
            // decode call taking 20-70ms per (320x240!) frame - only ever reproduces in an
            // unoptimized debug build (a Release build keeps every frame comfortably under the
            // ~67ms/frame budget at 15fps, dropped=0), so it's not a real decode throughput
            // problem. Tried multi-threaded decode here as a workaround, confirmed it does clear
            // up the debug-build stutter, but it also produced visible tile-decode corruption
            // (vertical banding) - not worth it to paper over a debug-only slowdown, so left on
            // the single decode thread default.
            if (!mCodec.Init(aom_codec_av1_dx()))
            {
                return false;
            }

            mCurrentCluster = mSegment->GetFirst();
            mCurrentBlockEntry = nullptr;
            mParsingComplete = false;

            return true;
        }

        u32 AudioSampleRate() const override
        {
            return mAudioSampleRate;
        }

        u32 AudioChannels() const override
        {
            return mAudioChannels;
        }

        u32 AudioBitsPerSample() const override
        {
            return mAudioBitsPerSample;
        }

        bool HasAudio() const override
        {
            return mAudioTrack != nullptr;
        }

        bool DecodeVideo(const MkvEncodedPacket& packet, MkvVideoFrame& frame) override
        {
            frame.mPtsNs = packet.mPtsNs;
            frame.mFileOffset = packet.mFileOffset;
            return DecodeAv1Frame(packet.mPayload, frame.mPixels);
        }

        // Vorbis packets decode to a variable number of PCM sample frames each, so pcmOut's
        // size isn't knowable up front the way a fixed-format PCM passthrough's is. Non-Vorbis
        // (legacy raw A_PCM) files are passed straight through unchanged for backwards
        // compatibility with any webm converted before Vorbis audio was added.
        bool DecodeAudio(const MkvEncodedPacket& packet, std::vector<u8>& pcmOut) override
        {
            pcmOut.clear();
            if (packet.mPayload.empty())
            {
                return false;
            }

            if (!mIsVorbisAudio)
            {
                pcmOut = packet.mPayload;
                return true;
            }

            return mVorbisDecoder.Decode(packet.mPayload, mAudioChannels, pcmOut);
        }

    private:
        bool TryOpenFile(const std::string& path)
        {
            mMovieFile = mFs.OpenFile(path.c_str(), "rb");
            if (!mMovieFile.GetFile())
            {
                return false;
            }

            mReader = std::make_unique<mkvparser::MkvReader>(mMovieFile.GetFile());

            mkvparser::EBMLHeader header;
            long long pos = 0;
            if (header.Parse(mReader.get(), pos) < 0)
            {
                Cleanup();
                return false;
            }

            mkvparser::Segment* pSegment = nullptr;
            if (mkvparser::Segment::CreateInstance(mReader.get(), pos, pSegment) != 0)
            {
                Cleanup();
                return false;
            }
            mSegment.reset(pSegment);

            if (mSegment->Load() < 0)
            {
                Cleanup();
                return false;
            }

            return true;
        }

        bool DecodeAv1Frame(const std::vector<u8>& compressedFrame, std::vector<u8>& rgbaPixels)
        {
            if (compressedFrame.empty())
            {
                return false;
            }

            aom_codec_err_t status = aom_codec_decode(mCodec.Get(), compressedFrame.data(), static_cast<unsigned int>(compressedFrame.size()), nullptr);
            if (status != AOM_CODEC_OK)
            {
                // A lost frame leaves every frame that references it with garbage blocks until
                // the next key frame
                LOG_WARNING("FMV: AV1 decode failed (%s: %s) on a %zu byte frame", aom_codec_err_to_string(status),
                    aom_codec_error_detail(mCodec.Get()) ? aom_codec_error_detail(mCodec.Get()) : "", compressedFrame.size());
                return false;
            }

            aom_codec_iter_t iter = nullptr;
            aom_image_t* pImage = nullptr;
            while ((pImage = aom_codec_get_frame(mCodec.Get(), &iter)) != nullptr)
            {
                ConvertI420ToRGBA(pImage, rgbaPixels);
                return true;
            }

            LOG_WARNING("FMV: AV1 decode gave no frame for a %zu byte frame", compressedFrame.size());
            return false;
        }

        void Cleanup()
        {
            mCodec.Reset();

            mVorbisDecoder.Reset();
            mIsVorbisAudio = false;

            // Reset in this order (segment, then reader, then file) to mirror the ownership
            // chain: the segment references the reader, and the reader (constructed from an
            // already-open FILE*, see MkvReader(FILE*)) never closes the file itself.
            mSegment.reset();
            mReader.reset();
            mMovieFile.Close();

            mVideoTrack = nullptr;
            mAudioTrack = nullptr;
            mVideoTrackNumber = 0;
            mAudioTrackNumber = 0;
            mCurrentCluster = nullptr;
            mCurrentBlockEntry = nullptr;
            mCurrentFrameIndex = 0;
            mParsingComplete = false;
            mAudioSampleRate = 44100;
            mAudioChannels = 2;
            mAudioBitsPerSample = 16;
            mWidth = 640;
            mHeight = 240;
        }

        FileSystem& mFs;
        AutoFILE mMovieFile;
        std::unique_ptr<mkvparser::MkvReader> mReader;
        std::unique_ptr<mkvparser::Segment> mSegment;
        const mkvparser::VideoTrack* mVideoTrack = nullptr;
        const mkvparser::AudioTrack* mAudioTrack = nullptr;
        std::deque<MkvVideoFrame> mVideoFrames;
        std::deque<MkvAudioChunk> mAudioChunks;
        const mkvparser::Cluster* mCurrentCluster = nullptr;
        const mkvparser::BlockEntry* mCurrentBlockEntry = nullptr;
        int mCurrentFrameIndex = 0;
        std::atomic_bool mParsingComplete = false;
        AutoAomCodecCtx mCodec;
        int mVideoTrackNumber = 0;
        int mAudioTrackNumber = 0;
        u32 mWidth = 640;
        u32 mHeight = 240;
        u32 mAudioSampleRate = 44100;
        u32 mAudioChannels = 2;
        u32 mAudioBitsPerSample = 16;
        VorbisAudioDecoder mVorbisDecoder;
        bool mIsVorbisAudio = false;
    };

    // Plays one of the game's own movie files: AE's DDV, or AO's PSX STR (also named .DDV). Which one
    // it is can be told from the first bytes. The pictures and sound are decoded as the file is
    // demuxed, so a "packet" here already holds the frame's RGBA pixels or its PCM.
    class LegacyMoviePlayer final : public IMoviePlayer
    {
    public:
        explicit LegacyMoviePlayer(FileSystem& fs)
            : mFs(fs)
        {
        }

        bool Open(const char_type* pMovieName) override
        {
            if (!pMovieName || !*pMovieName)
            {
                return false;
            }

            u32 magic = 0;
            {
                AutoFILE file = mFs.OpenFile(pMovieName, "rb");
                if (!file.GetFile() || fread(&magic, sizeof(magic), 1, file.GetFile()) != 1)
                {
                    return false;
                }
            }

            // A DDV starts with "DDV", a PSX STR with the sector marker of its first sector
            const u32 kDdvMagic = 0x564444;
            if (magic == kDdvMagic)
            {
                mSource = std::make_unique<relive::DDVAe>(mFs, pMovieName, nullptr);
            }
            else
            {
                mSource = std::make_unique<relive::PsxStrDemuxer>(mFs, pMovieName);
            }
            return true;
        }

        bool Parse() override
        {
            if (!mSource || !mSource->ReadInfo())
            {
                return false;
            }

            mAudioSampleRate = mSource->AudioSampleRate();
            mAudioChannels = mSource->AudioChannels();
            mAudioBitsPerSample = mSource->AudioBitsPerSample();
            mHasAudio = mAudioSampleRate > 0 && mAudioChannels > 0 && mAudioBitsPerSample == 16;

            // A PSX STR has no header, the size is the first picture's. It is kept for the first
            // DemuxNext.
            if (mSource->FrameWidth() > 0 && mSource->FrameHeight() > 0)
            {
                mWidth = mSource->FrameWidth();
                mHeight = mSource->FrameHeight();
            }
            else
            {
                mHaveStepped = true;
                mHaveFrame = mSource->StepFrame();
                if (!mHaveFrame)
                {
                    return false;
                }
                mWidth = mSource->FrameWidth();
                mHeight = mSource->FrameHeight();
            }
            return mWidth > 0 && mHeight > 0;
        }

        bool DemuxNext(MkvEncodedPacket& packet) override
        {
            packet = {};
            if (mAudioPending)
            {
                packet = std::move(mPendingAudioPacket);
                mAudioPending = false;
                return true;
            }

            if (!mHaveStepped)
            {
                mHaveFrame = mSource->StepFrame();
            }
            mHaveStepped = false;
            if (!mHaveFrame)
            {
                return false;
            }

            // The pictures are 15 per second, and the sound is counted in samples so it can't drift
            packet.mPtsNs = static_cast<u64>(mFrameIndex) * 1000000000ULL / kFrameRate;
            packet.mFileOffset = static_cast<long long>(mFrameIndex);
            packet.mTrackNumber = kVideoTrack;
            ComposeFrame(packet.mPayload);

            std::vector<u8> audio = mSource->GetAudioFrames();
            if (mHasAudio && !audio.empty())
            {
                const u32 blockAlign = (mAudioBitsPerSample / 8u) * mAudioChannels;
                mPendingAudioPacket = {};
                mPendingAudioPacket.mPtsNs = mAudioSamples * 1000000000ULL / mAudioSampleRate;
                mPendingAudioPacket.mFileOffset = static_cast<long long>(mFrameIndex);
                mPendingAudioPacket.mTrackNumber = kAudioTrack;
                mAudioSamples += audio.size() / blockAlign;
                mPendingAudioPacket.mPayload = std::move(audio);
                mAudioPending = true;
            }

            mFrameIndex++;
            return true;
        }

        bool DecodeVideo(const MkvEncodedPacket& packet, MkvVideoFrame& frame) override
        {
            frame.mPtsNs = packet.mPtsNs;
            frame.mFileOffset = packet.mFileOffset;
            frame.mPixels = packet.mPayload;
            return !frame.mPixels.empty();
        }

        bool DecodeAudio(const MkvEncodedPacket& packet, std::vector<u8>& pcmOut) override
        {
            pcmOut = packet.mPayload;
            return !pcmOut.empty();
        }

        int VideoTrackNumber() const override { return kVideoTrack; }
        u32 Width() const override { return mWidth; }
        u32 Height() const override { return mHeight; }
        bool HasAudio() const override { return mHasAudio; }
        u32 AudioSampleRate() const override { return mAudioSampleRate; }
        u32 AudioChannels() const override { return mAudioChannels; }
        u32 AudioBitsPerSample() const override { return mAudioBitsPerSample; }

    private:
        static constexpr int kVideoTrack = 1;
        static constexpr int kAudioTrack = 2;
        static constexpr u64 kFrameRate = 15;

        // Some PSX STR movies change size part way through. The picture is the size of the first
        // frame, a different one is put in its top left corner (or cut to fit).
        void ComposeFrame(std::vector<u8>& out) const
        {
            const std::vector<u8>& src = mSource->GetPixels();
            const u32 srcW = mSource->FrameWidth();
            const u32 srcH = mSource->FrameHeight();
            if (srcW == mWidth && srcH == mHeight)
            {
                out = src;
                return;
            }

            out.assign(static_cast<size_t>(mWidth) * mHeight * sizeof(u32), 0);
            const u32 copyW = std::min(srcW, mWidth);
            const u32 copyH = std::min(srcH, mHeight);
            for (u32 y = 0; y < copyH; ++y)
            {
                std::memcpy(out.data() + static_cast<size_t>(y) * mWidth * sizeof(u32), src.data() + static_cast<size_t>(y) * srcW * sizeof(u32), static_cast<size_t>(copyW) * sizeof(u32));
            }
        }

        FileSystem& mFs;
        std::unique_ptr<relive::IFmvSource> mSource;
        bool mHaveStepped = false;
        bool mHaveFrame = false;
        bool mAudioPending = false;
        MkvEncodedPacket mPendingAudioPacket;
        u32 mFrameIndex = 0;
        u64 mAudioSamples = 0;
        bool mHasAudio = false;
        u32 mWidth = 640;
        u32 mHeight = 240;
        u32 mAudioSampleRate = 0;
        u32 mAudioChannels = 0;
        u32 mAudioBitsPerSample = 0;
    };

    using MkvPacketQueue = AVQueue<MkvEncodedPacket, 128u>;
    using MkvVideoQueue = AVQueue<MkvVideoFrame, kMaxBufferedVideoFrames + 1u>;
    using MkvAudioQueue = AVQueue<MkvAudioChunk, 128u>;

    class MkvMoviePipeline final
    {
    public:
        MkvMoviePipeline(IMoviePlayer& movie, MkvVideoQueue& videoQueue, MkvAudioQueue& audioQueue)
            : mMovie(movie)
            , mVideoQueue(videoQueue)
            , mAudioQueue(audioQueue)
            , mDemuxThread(&MkvMoviePipeline::DemuxRun, this)
            , mVideoThread(&MkvMoviePipeline::VideoRun, this)
            , mAudioThread(&MkvMoviePipeline::AudioRun, this)
        {
        }

        ~MkvMoviePipeline()
        {
            mStop = true;
            Join(mDemuxThread);
            Join(mVideoThread);
            Join(mAudioThread);
        }

        MkvMoviePipeline(const MkvMoviePipeline&) = delete;
        MkvMoviePipeline& operator=(const MkvMoviePipeline&) = delete;

        bool VideoComplete() const
        {
            return mVideoComplete && mVideoQueue.Empty();
        }

        bool AudioComplete() const
        {
            return mAudioComplete && mAudioQueue.Empty();
        }

    private:
        static void Join(std::thread& thread)
        {
            if (thread.joinable())
            {
                thread.join();
            }
        }

        void DemuxRun()
        {
            MkvEncodedPacket packet;
            while (!mStop && mMovie.DemuxNext(packet))
            {
                MkvPacketQueue& queue = packet.mTrackNumber == mMovie.VideoTrackNumber() ? mVideoPackets : mAudioPackets;
                while (!mStop && !queue.TryPush(packet))
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                packet = {};
            }
            mDemuxComplete = true;
        }

        void VideoRun()
        {
            MkvEncodedPacket packet;
            while (!mStop && (!mDemuxComplete || !mVideoPackets.Empty()))
            {
                if (!mVideoPackets.TryPop(packet))
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    continue;
                }

                MkvVideoFrame frame;
                if (mMovie.DecodeVideo(packet, frame))
                {
                    while (!mStop && !mVideoQueue.TryPush(frame))
                    {
                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    }
                }
                packet = {};
            }
            mVideoComplete = true;
        }

        void AudioRun()
        {
            MkvEncodedPacket packet;
            while (!mStop && (!mDemuxComplete || !mAudioPackets.Empty()))
            {
                if (!mAudioPackets.TryPop(packet))
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    continue;
                }

                MkvAudioChunk chunk;
                chunk.mPtsNs = packet.mPtsNs;
                chunk.mFileOffset = packet.mFileOffset;
                if (!mMovie.DecodeAudio(packet, chunk.mBuffer))
                {
                    packet = {};
                    continue;
                }
                while (!mStop && !mAudioQueue.TryPush(chunk))
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                packet = {};
            }
            mAudioComplete = true;
        }

        IMoviePlayer& mMovie;
        MkvVideoQueue& mVideoQueue;
        MkvAudioQueue& mAudioQueue;
        MkvPacketQueue mVideoPackets;
        MkvPacketQueue mAudioPackets;
        std::atomic_bool mStop = false;
        std::atomic_bool mDemuxComplete = false;
        std::atomic_bool mVideoComplete = false;
        std::atomic_bool mAudioComplete = false;
        std::thread mDemuxThread;
        std::thread mVideoThread;
        std::thread mAudioThread;
    };

    // Real IMovieSyncClock backing MoviePlayback's sync - see MovieFrameSync.hpp for the fake
    // used by MovieFrameSyncTests.cpp instead of this.
    class RealMovieSyncClock final : public IMovieSyncClock
    {
    public:
        explicit RealMovieSyncClock(u64 clockMs)
            : mClockMs(clockMs)
        {
        }

        u64 ClockMs() const override
        {
            return mClockMs;
        }

        bool SkipRequested() const override
        {
            return AreMovieSkippingInputsHeld();
        }

    private:
        const u64 mClockMs;
    };

static void Render_DDV_Frame(Poly_FT4* poly)
{
    IRenderer::GetRenderer()->Draw(*poly);
    IRenderer::GetRenderer()->Clear(0, 0, 0);
    IRenderer::GetRenderer()->EndFrame();
    IRenderer::GetRenderer()->StartFrame();
}

// A movie being played a bit at a time: Movie calls Update() once per main loop iteration.
class MoviePlayback final
{
public:
    MoviePlayback(const std::string& name, FileSystem& fs)
        : mName(name)
        , mFs(fs)
    {
    }

    ~MoviePlayback()
    {
        if (!mOpened)
        {
            return;
        }

        mPipeline.reset();

        LOG_INFO("FMV playback %s: finished rendered=%u dropped=%u staleDisplayed=%u invalidDisplayed=%u", mName.c_str(),
            mRenderedFrameCount, mDroppedFrameCount, mStaleFrameDisplayCount, mInvalidDisplayedFrameCount);

        if (mAudioStream)
        {
            SND_StopAll();
            mAudioStream->Stop();
            mAudioStream.reset();
        }
    }

    MoviePlayback(const MoviePlayback&) = delete;
    MoviePlayback& operator=(const MoviePlayback&) = delete;

    // Returns false if the movie can't be played.
    bool Open()
    {
        // A webm (the HD movie) is played if there is one, if not the game's own file
        if (IsWebmName(mName))
        {
            mMovie = std::make_unique<WebmMoviePlayer>(mFs);
        }
        else
        {
            mMovie = std::make_unique<LegacyMoviePlayer>(mFs);
        }
        if (!mMovie->Open(mName.c_str()) || !mMovie->Parse())
        {
            return false;
        }
        mOpened = true;

        LOG_INFO("FMV playback %s: started", mName.c_str());
        mLastDisplayUpdateMs = SYS_GetTicks();

        mHasAudio = mMovie->HasAudio();
        SDLSoundSystem* pSound = SDLSoundSystem::Get();
        if (mHasAudio && pSound && mMovie->AudioBitsPerSample() == 16)
        {
            mAudioStream = pSound->CreateStream(mMovie->AudioSampleRate(), mMovie->AudioChannels(), std::max<u32>(mMovie->AudioSampleRate() * 4u, 4096u));
        }
        else
        {
            mNoAudioOrAudioError = true;
        }

        mFmvFrame.mData.mWidth = mMovie->Width();
        mFmvFrame.mData.mHeight = mMovie->Height();
        mFmvFrame.mData.mPixels = std::make_shared<std::vector<u8>>();
        mFmvFrame.mData.mPixels->resize(mFmvFrame.mData.mWidth * mFmvFrame.mData.mHeight * sizeof(RGBA32));

        mPoly.SetXYWH(0, 0, 640, 240);
        mPoly.mCam = &mFmvFrame;

        mBlockAlign = (mMovie->AudioBitsPerSample() / 8u) * mMovie->AudioChannels();
        mAudioBufferSamples = std::max<u32>(mMovie->AudioSampleRate() * 4u, 4096u);
        mAudioFinished = !mHasAudio || mNoAudioOrAudioError;

        mPipeline = std::make_unique<MkvMoviePipeline>(*mMovie, mVideoQueue, mAudioQueue);
        return true;
    }

    // Plays until a frame has been shown or it has to wait for the decoder or the audio.
    // Finishes once the movie has played or been skipped.
    ModalState Update()
    {
        // Between a yield and now it was only waiting for the next frame's turn
        if (mYieldedAtNs != 0)
        {
            IRenderer::GetRenderer()->AddIdleTime(SDL_GetTicksNS() - mYieldedAtNs);
            mYieldedAtNs = 0;
        }

        for (;;)
        {
            switch (Step())
            {
                case StepResult::eContinue:
                    break;

                case StepResult::eYield:
                    PSX_VSync(VSyncMode::UncappedFps);
                    mYieldedAtNs = SDL_GetTicksNS();
                    return ModalState::eRunning;

                case StepResult::eFinished:
                    return ModalState::eFinished;
            }
        }
    }

private:
    static bool IsWebmName(const std::string& name)
    {
        const std::string::size_type dot = name.find_last_of('.');
        if (dot == std::string::npos)
        {
            return true;
        }
        std::string ext = name.substr(dot);
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return ext == ".webm" || ext == ".mkv";
    }

    enum class StepResult
    {
        eContinue,
        eYield,
        eFinished,
    };

    StepResult Step()
    {
        if (!mPendingFrame && mVideoQueue.Empty() && mPipeline->VideoComplete())
        {
            return StepResult::eFinished;
        }

        // Before anything it might wait for (the audio to get going, a frame to be decoded), so a movie can always
        // be skipped
        if (AreMovieSkippingInputsHeld())
        {
            return StepResult::eFinished;
        }

        FeedAudio();

        if (mHasAudio && !mAudioStarted && !mAudioFinished && !mNoAudioOrAudioError)
        {
            if ((SYS_GetTicks() & 255) < 2)
            {
                LOG_INFO("FMV playback %s: waiting for audio preroll samples=%u pending=%zu", mName.c_str(),
                    mAudioSamplesSubmitted, mPendingAudioChunks.size());
            }
            // -dump_audio renders the audio a frame at a time, so the clock only moves if it's asked to
            SDLSoundSystem::DumpFrame();
            return StepResult::eYield;
        }

        if (!mPendingFrame)
        {
            MkvVideoFrame frame;
            if (!mVideoQueue.TryPop(frame))
            {
                if (mPipeline->VideoComplete())
                {
                    return StepResult::eFinished;
                }
                return StepResult::eYield;
            }

            // GetGeneratedAudioSamples() counts samples at the mixer's fixed output rate
            // (every stream, including this movie's, gets resampled to it - see
            // AudioStream) - so it must be divided by that device rate here, not
            // by the movie's own AudioSampleRate(). AE's DDV audio happens to already be 44100Hz,
            // matching the (also 44100Hz) device rate, which is why this was previously masked;
            // AO's true 18900Hz stream exposed it as frames dropping and audio going out of sync.
            LOG_INFO("FMV playback %s: dequeued offset=%lld pts=%llu clock=%llu", mName.c_str(), frame.mFileOffset,
                static_cast<unsigned long long>(frame.mPtsNs),
                static_cast<unsigned long long>(AudioClockMs()));

            mPendingFrame = std::move(frame);
        }

        if (AreMovieSkippingInputsHeld())
        {
            return StepResult::eFinished;
        }

        const u64 frameMs = mPendingFrame->mPtsNs / 1000000ULL;
        RealMovieSyncClock syncClock(UpdateMovieClock());
        const MovieFrameOutcome syncOutcome = ProcessMovieFrameSync(frameMs, syncClock);
        if (syncOutcome == MovieFrameOutcome::Wait)
        {
            // Ahead of the movie clock, show it on a later tick
            SDLSoundSystem::DumpFrame();
            return StepResult::eYield;
        }

        MkvVideoFrame frame = std::move(*mPendingFrame);
        mPendingFrame.reset();

        if (syncOutcome == MovieFrameOutcome::Dropped)
        {
            ++mDroppedFrameCount;

            // Otherwise, with a big enough backlog of stale/behind frames to drop, the screen
            // sits on whatever was last actually rendered for however long the backlog takes to
            // clear, then jumps straight to current - looks frozen, then hitches. Occasionally
            // painting one of the stale frames anyway (throttled by wall-clock time so it
            // doesn't slow down actually catching up) makes it read as fast-forwarding instead.
            const u64 nowMs = SYS_GetTicks();
            if (ShouldDisplayStaleFrame(nowMs, mLastDisplayUpdateMs))
            {
                ++mStaleFrameDisplayCount;
                DisplayFrame(frame);
                LOG_INFO("FMV playback %s: stale frame while catching up offset=%lld pts=%llu dropped=%u queued=%zu",
                    mName.c_str(), frame.mFileOffset, static_cast<unsigned long long>(frame.mPtsNs),
                    mDroppedFrameCount, mVideoQueue.Size());
            }
            return StepResult::eContinue;
        }

        if (syncOutcome == MovieFrameOutcome::SkippedByUserInput)
        {
            return StepResult::eFinished;
        }

        LOG_INFO("FMV playback: render frame pts=%llu queued=%zu", static_cast<unsigned long long>(frame.mPtsNs), mVideoQueue.Size());
        ++mRenderedFrameCount;
        DisplayFrame(frame);
        LOG_INFO("FMV playback %s: screen frame=%u offset=%lld pts=%llu clock=%llu queued=%zu", mName.c_str(), mRenderedFrameCount,
            frame.mFileOffset, static_cast<unsigned long long>(frame.mPtsNs),
            static_cast<unsigned long long>(AudioClockMs()),
            mVideoQueue.Size());

        return StepResult::eYield;
    }

    // Samples of the movie's audio the device has played. The start sample is where the device
    // gets to the sound, which is after the samples queued ahead of it when it was started, so
    // this is 0 until then.
    u64 AudioSamplesPlayed() const
    {
        const u64 generated = SDLSoundSystem::Get()->GetGeneratedAudioSamples();
        return generated > mAudioStartSample ? generated - mAudioStartSample : 0;
    }

    u64 AudioClockMs() const
    {
        return mAudioStarted ? AudioSamplesPlayed() * 1000 / SDLSoundSystem::Get()->GetDeviceSampleRate() : 0;
    }

    // Follows the audio while it plays. The video can outlast the audio by a few seconds, and
    // some movies have none, so otherwise it keeps going on wall-clock time.
    u64 UpdateMovieClock()
    {
        return mMovieClock.Update(mAudioStarted ? std::optional<u64>(AudioClockMs()) : std::nullopt, SYS_GetTicks());
    }

    // Moves decoded audio into the movie's audio stream as it has room, starting it once enough
    // has been buffered.
    void FeedAudio()
    {
        MkvAudioChunk audioChunk;
        while (mAudioQueue.TryPop(audioChunk))
        {
            mPendingAudioChunks.push_back(std::move(audioChunk));
        }

        const u32 maxBufferedSamples = mAudioBufferSamples - std::min<u32>(mAudioBufferSamples / 4u, 1024u);
        while (!mNoAudioOrAudioError && mHasAudio && !mPendingAudioChunks.empty())
        {
            const u32 bufferedSamples = mAudioStream->BufferedFrames();
            if (bufferedSamples >= maxBufferedSamples)
            {
                break;
            }

            MkvAudioChunk& pendingChunk = mPendingAudioChunks.front();
            const u32 pendingSamples = static_cast<u32>(pendingChunk.mBuffer.size() / std::max<u32>(1u, mBlockAlign));
            if (pendingSamples == 0)
            {
                mPendingAudioChunks.pop_front();
                continue;
            }

            const u32 samplesToWrite = std::min(pendingSamples, maxBufferedSamples - bufferedSamples);

            u64 audioHash = 1469598103934665603ULL;
            const size_t bytesToWrite = static_cast<size_t>(samplesToWrite) * mBlockAlign;
            for (size_t byteIndex = 0; byteIndex < bytesToWrite; ++byteIndex)
            {
                audioHash ^= pendingChunk.mBuffer[byteIndex];
                audioHash *= 1099511628211ULL;
            }

            // The chunk's bytes are 16 bit samples, in the byte order of this machine
            std::vector<s16> pcm(bytesToWrite / sizeof(s16));
            std::memcpy(pcm.data(), pendingChunk.mBuffer.data(), bytesToWrite);
            const u32 written = mAudioStream->Write(pcm.data(), samplesToWrite);
            ++mAudioWriteCount;
            LOG_INFO("FMV playback %s: audio write=%u sourceOffset=%lld pts=%llu buffered=%u samples=%u hash=%llu gen=%llu queued=%u",
                mName.c_str(), mAudioWriteCount, pendingChunk.mFileOffset,
                static_cast<unsigned long long>(pendingChunk.mPtsNs), bufferedSamples, written,
                static_cast<unsigned long long>(audioHash), static_cast<unsigned long long>(SDLSoundSystem::Get()->GetGeneratedAudioSamples()), SDLSoundSystem::Get()->GetQueuedAudioSamples());
            mAudioSamplesSubmitted += written;
            pendingChunk.mBuffer.erase(pendingChunk.mBuffer.begin(), pendingChunk.mBuffer.begin() + written * mBlockAlign);
            if (pendingChunk.mBuffer.empty())
            {
                mPendingAudioChunks.pop_front();
            }

            if (!mAudioStarted && (mAudioSamplesSubmitted >= mMovie->AudioSampleRate() / 5u || mPipeline->AudioComplete()))
            {
                mAudioStream->Start();
                // The sound starts at the mixer's position, which is ahead of the device by what's
                // queued: count from when the device gets to it, or the audio clock runs early and
                // the end check below stops the sound before the device has played it all
                mAudioStartSample = SDLSoundSystem::Get()->GetGeneratedAudioSamples() + SDLSoundSystem::Get()->GetQueuedAudioSamples();
                mAudioStarted = true;
            }
        }

        // AudioSamplesPlayed counts at the device's rate, the submitted samples at the movie's
        if (mAudioStarted && !mAudioFinished && mPipeline->AudioComplete() && mPendingAudioChunks.empty()
            && AudioSamplesPlayed() * mMovie->AudioSampleRate() / SDLSoundSystem::Get()->GetDeviceSampleRate() >= mAudioSamplesSubmitted)
        {
            SND_StopAll();
            mAudioStream->Stop();
            mAudioStarted = false;
            mAudioFinished = true;
            LOG_INFO("FMV playback %s: audio finished samples=%u", mName.c_str(), mAudioSamplesSubmitted);
        }
    }

    // Shared by both the normal (in-sync) render path and the stale-frame-while-catching-up
    // path (see ShouldDisplayStaleFrame) - both paint real decoded pixels to the screen, so both
    // should feed the same non-increasing-screen-content diagnostic below.
    void DisplayFrame(const MkvVideoFrame& f)
    {
        std::memcpy(mFmvFrame.mData.mPixels->data(), f.mPixels.data(), f.mPixels.size());

        mPoly.mCam->mUniqueId = UniqueResId{};
        Render_DDV_Frame(&mPoly);

        // Keep the "camera" ScreenManager draws into the ordering table every tick (behind
        // whatever Movie's own direct Render_DDV_Frame presents while a movie is actively
        // playing) in sync with the last FMV frame actually shown. CameraSwapper deliberately
        // doesn't apply its own (real, pre-chain) camera to ScreenManager until an entire
        // multi-FMV chain finishes, so without this, ScreenManager's per-tick draw is stuck
        // showing whatever camera was active before the chain even started - invisible while a
        // movie's own rendering is running, but visible as a one-tick flash of that stale camera
        // in the gap between one chained FMV finishing and the next one starting (see
        // CameraSwapper's ePlay2FMVs_9/ePlay3FMVs_10).
        if (gScreenManager)
        {
            gScreenManager->DecompressCameraToVRam(mFmvFrame);
        }

        // mFileOffset already comes from the demuxer strictly increasing (each video packet
        // occupies a later position in the file than the last) - the same "same or earlier
        // offset shown twice" pipeline bug a full pixel-content hash would have been trying to
        // catch here shows up for free as this offset failing to have advanced, no need to hash
        // ~300KB of every displayed frame to get that.
        if (mHaveLastDisplayedOffset && f.mFileOffset <= mLastDisplayedOffset)
        {
            ++mInvalidDisplayedFrameCount;
            LOG_ERROR("FMV playback %s: non-increasing screen offset=%lld previous=%lld pts=%llu",
                mName.c_str(), f.mFileOffset, mLastDisplayedOffset, static_cast<unsigned long long>(f.mPtsNs));
        }
        mHaveLastDisplayedOffset = true;
        mLastDisplayedOffset = f.mFileOffset;
        mLastDisplayUpdateMs = SYS_GetTicks();
    }

    const std::string mName;
    bool mOpened = false;

    FileSystem& mFs;
    std::unique_ptr<IMoviePlayer> mMovie;
    MkvVideoQueue mVideoQueue;
    MkvAudioQueue mAudioQueue;
    // Decodes into the queues above on its own threads, so it's declared after them
    std::unique_ptr<MkvMoviePipeline> mPipeline;

    // When Update last gave the main loop its turn, for the frame stats' idle time
    u64 mYieldedAtNs = 0;

    // A dequeued frame that's ahead of the audio clock, waiting to be shown
    std::optional<MkvVideoFrame> mPendingFrame;

    CamResource mFmvFrame;
    Poly_FT4 mPoly = {};

    bool mHasAudio = false;
    std::shared_ptr<AudioStream> mAudioStream;
    bool mNoAudioOrAudioError = false;
    std::deque<MkvAudioChunk> mPendingAudioChunks;
    u64 mAudioStartSample = 0;
    u32 mBlockAlign = 0;
    u32 mAudioBufferSamples = 0;
    u32 mAudioSamplesSubmitted = 0;
    u32 mAudioWriteCount = 0;
    bool mAudioStarted = false;
    bool mAudioFinished = false;
    MovieClock mMovieClock;

    u32 mRenderedFrameCount = 0;
    u32 mDroppedFrameCount = 0;
    u32 mStaleFrameDisplayCount = 0;
    u32 mInvalidDisplayedFrameCount = 0;
    bool mHaveLastDisplayedOffset = false;
    long long mLastDisplayedOffset = 0;
    u64 mLastDisplayUpdateMs = 0;
};

s32 Movie::gMovieRefCount = 0;

void Movie::VScreenChanged()
{
    // Null sub 0x4E02A0
}

void Movie::Init()
{
    SetSurviveDeathReset(true);
    SetUpdateDuringCamSwap(true);

    SetType(ReliveTypes::eMovie);

    ++Movie::gMovieRefCount;
}

Movie::Movie(const char_type* pName, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
    , mFs(resMan.Fs())
{
    mName = resMan.FmvPath(pName);
    Init();
}

Movie::~Movie() = default;

void Movie::VUpdate()
{
    if (GetGameAutoPlayer().IsPlaying() || GetGameAutoPlayer().IsRecording() || mName.empty())
    {
        Finish();
        return;
    }

    // The music and sounds fade out over the movie's first moments instead of being cut off (a
    // thump). libsnd applies the key offs at its next tick, so the longer release is for the next
    // moments
    if (PsxSoundEngine* pPs1Sound = PsxSoundEngine::Get())
    {
        pPs1Sound->FadeOutNextKeyOffs(250, 250);
    }
    SND_StopAll();

    // The game is frozen while the movie plays, see VModalUpdate
    StartModal();
}

ModalState Movie::VModalUpdate()
{
    if (!mPlayback)
    {
        // Don't let the key that started the movie skip it
        if (AreMovieSkippingInputsHeld() || Input_IsVKPressed_4EDD40(VK_RETURN))
        {
            return ModalState::eRunning;
        }

        mPlayback = std::make_unique<MoviePlayback>(mName, mFs);
        if (!mPlayback->Open())
        {
            Finish();
            return ModalState::eFinished;
        }
    }

    if (mPlayback->Update() == ModalState::eFinished)
    {
        Finish();
        return ModalState::eFinished;
    }
    return ModalState::eRunning;
}

void Movie::Finish()
{
    mPlayback.reset();

    PSX_VSync(VSyncMode::LimitFps);

    --Movie::gMovieRefCount;

    SetDead(true);
}

void Movie::EndAll()
{
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eMovie && !pObj->GetDead())
        {
            static_cast<Movie*>(pObj)->Finish();
            pObj->SetSurviveDeathReset(false);
        }
    }
}

bool AreMovieSkippingInputsHeld()
{
    // A script's or the bot's buttons skip it as a pad's do
    if ((Input().mAutomationInput & MOVIE_SKIPPER_GAMEPAD_INPUTS) != 0)
    {
        return true;
    }

    if (Input().IsJoyStickEnabled())
    {
        return (Input_Read_Pad(sCurrentControllerIndex) & MOVIE_SKIPPER_GAMEPAD_INPUTS) != 0;
    }
    else
    {
        return Input_IsVKPressed_4EDD40(VK_ESCAPE) || Input_IsVKPressed_4EDD40(VK_RETURN);
    }
}
