#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/Opaque.h>
#include <rkit/Core/RefCounted.h>
#include <rkit/Core/Vector.h>

#include <rkit/Math/Vec.h>

namespace rgame
{;
	struct BSPModel final : public rkit::RefCounted
	{
		struct NodeIndex
		{
			uint32_t m_index : 31 = 0;
			uint32_t m_isLeaf : 1 = 0;
		};

		struct Node
		{
			uint32_t m_plane = 0;

			NodeIndex m_front;
			NodeIndex m_back;

			int16_t m_minBounds[3] = {};
			int16_t m_maxBounds[3] = {};

			uint16_t m_firstFace = 0;
			uint16_t m_numFaces = 0;
		};

		struct Leaf
		{
			uint32_t m_contentFlags = 0;

			int16_t m_cluster = 0;
			int16_t m_area = 0;

			int16_t m_minBounds[3] = {};
			int16_t m_maxBounds[3] = {};

			uint16_t m_firstLeafFace = 0;
			uint16_t m_numLeafFaces = 0;

			uint16_t m_firstLeafBrush = 0;
			uint16_t m_numLeafBrushes = 0;
		};

		struct TexMetadata
		{
			static const uint32_t kFlagSky = (1 << 2);
			static const uint32_t kFlagWater = (1 << 3);

			uint32_t m_flags = 0;
			int32_t m_value = 0;
		};

		struct Face
		{
			uint16_t m_plane = 0;
			uint16_t m_texture = 0;

			uint32_t m_firstTri = 0;
			uint32_t m_numTris = 0;
		};

		struct Plane
		{
			rkit::math::Vec3 m_normal;
			float m_dist = 0.f;
			uint32_t m_flags = 0;
		};

		struct Brush
		{
			uint32_t m_firstBrushSide = 0;
			uint32_t m_numBrushSides = 0;
			uint32_t m_contents = 0;
		};

		struct BrushSide
		{
			uint16_t m_plane = 0;
			uint16_t m_texInfo = 0;
		};

		struct Model
		{
			rkit::math::Vec3 m_mins;
			rkit::math::Vec3 m_maxs;
			rkit::math::Vec3 m_origin;

			NodeIndex m_headNode;
			uint32_t m_firstFace = 0;
			uint32_t m_numFaces = 0;
		};

		struct FaceTriGroup
		{
			size_t m_numLightMapGroups = 0;
			size_t m_numMaterialGroups = 0;
		};

		rkit::Vector<Node> m_nodes;
		rkit::Vector<Leaf> m_leafs;
		rkit::Vector<TexMetadata> m_texMetadata;
		rkit::Vector<Face> m_faces;
		rkit::Vector<Plane> m_planes;
		rkit::Vector<Brush> m_brushes;
		rkit::Vector<BrushSide> m_brushSides;
		rkit::Vector<Model> m_models;
	};
}
