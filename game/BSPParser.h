#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/RefCounted.h>
#include <rkit/Core/UniquePtr.h>
#include <rkit/Core/Vector.h>

#include "CIString.h"

namespace rgame
{
	struct BSPModel;

	struct BSPGPUData
	{
		struct SurfaceSpec
		{
			float m_normal[3] = {};
			float m_lightMapUVOffset = 0.f;
			uint32_t m_packedLMStyles = 0;
		};

		struct Vertex
		{
			float m_xyz[3] = {};
			float m_uv[2] = {};
			float m_lightMapUV[2] = {};
		};

		struct LightMapPixel
		{
			static constexpr float kMaxAmplitude = 2.0f;
			static constexpr float kAlphaAmplitudeMultiplier = (kMaxAmplitude - 1.0f) / 255.0f;

			uint8_t m_r = 0;
			uint8_t m_g = 0;
			uint8_t m_b = 0;
			uint8_t m_a = 0;
		};

		struct LightMap
		{
			rkit::Vector<LightMapPixel> m_data;
			uint16_t m_width = 0;
			uint16_t m_height = 0;
		};

		rkit::Vector<LightMap> m_lightMaps;
		rkit::Vector<SurfaceSpec> m_surfaceSpecBuffer;
		rkit::Vector<Vertex> m_verts;
	};

	struct BSPParseResult
	{
		struct TextureSpec
		{
			CIString m_path;
		};

		rkit::RCPtr<BSPModel> m_bspModel;
		rkit::Vector<TextureSpec> m_textureSpecs;

		BSPGPUData m_gpuData;
	};

	class BSPParser
	{
	public:
		static rkit::Optional<BSPParseResult> ParseModel(rkit::Span<const uint8_t> contents);
	};
}
