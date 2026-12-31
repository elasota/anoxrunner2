#include "BSPParser.h"

#include "BSPModel.h"
#include "Log.h"

#include <rkit/Core/Endian.h>
#include <rkit/Core/Optional.h>
#include <rkit/Core/Pair.h>
#include <rkit/Core/Stream.h>
#include <rkit/Core/Vector.h>

#include <rkit/Math/SoftFloat.h>

namespace rgame::bspformat
{
	enum class BSPLumpIndex
	{
		kEntities,
		kPlanes,
		kVerts,
		kVisibility,
		kNodes,
		kTexInfo,
		kFaces,
		kLightmaps,
		kLeafs,
		kLeafFaces,
		kLeafBrushes,
		kEdges,
		kFaceEdges,
		kModels,
		kBrushes,
		kBrushSides,
		kPop,
		kAreas,
		kAreaPortals,

		kCount,
	};

	struct BSPLump
	{
		rkit::endian::LittleUInt32_t m_offset;
		rkit::endian::LittleUInt32_t m_length;
	};

	struct BSPNode
	{
		rkit::endian::LittleUInt32_t m_plane;

		rkit::endian::LittleInt32_t m_front;
		rkit::endian::LittleInt32_t m_back;

		rkit::endian::LittleInt16_t m_minBounds[3];
		rkit::endian::LittleInt16_t m_maxBounds[3];

		rkit::endian::LittleUInt16_t m_firstFace;
		rkit::endian::LittleUInt16_t m_numFaces;
	};

	struct BSPLeaf
	{
		rkit::endian::LittleUInt32_t m_contentFlags;

		rkit::endian::LittleInt16_t m_cluster;
		rkit::endian::LittleInt16_t m_area;

		rkit::endian::LittleInt16_t m_minBounds[3];
		rkit::endian::LittleInt16_t m_maxBounds[3];

		rkit::endian::LittleUInt16_t m_firstLeafFace;
		rkit::endian::LittleUInt16_t m_numLeafFaces;

		rkit::endian::LittleUInt16_t m_firstLeafBrush;
		rkit::endian::LittleUInt16_t m_numLeafBrushes;
	};

	struct BSPTexInfo
	{
		static const uint32_t kFlagSky = (1 << 2);
		static const uint32_t kFlagWater = (1 << 3);

		rkit::endian::LittleFloat32_t m_uvVectors[2][4];
		rkit::endian::LittleUInt32_t m_flags;
		rkit::endian::LittleInt32_t m_value;
		char m_textureName[32] = {};
		rkit::endian::LittleInt32_t m_nextFrame;
	};

	struct BSPVertex
	{
		rkit::endian::LittleFloat32_t x;
		rkit::endian::LittleFloat32_t y;
		rkit::endian::LittleFloat32_t z;
	};

	struct BSPEdge
	{
		rkit::endian::LittleUInt16_t m_verts[2];
	};

	struct BSPFace
	{
		rkit::endian::LittleUInt16_t m_plane;
		rkit::endian::LittleInt16_t m_side;

		rkit::endian::LittleUInt32_t m_firstEdge;
		rkit::endian::LittleUInt16_t m_numEdges;
		rkit::endian::LittleUInt16_t m_texture;

		uint8_t m_lmStyles[4] = {};
		rkit::endian::LittleUInt32_t m_lightmapDataPos;
	};

	struct BSPPlane
	{
		rkit::endian::LittleFloat32_t m_normal[3];
		rkit::endian::LittleFloat32_t m_dist;
		rkit::endian::LittleUInt32_t m_flags;
	};

	struct BSPBrush
	{
		rkit::endian::LittleUInt32_t m_firstBrushSide;
		rkit::endian::LittleUInt32_t m_numBrushSides;
		rkit::endian::LittleUInt32_t m_contents;
	};

	struct BSPBrushSide
	{
		rkit::endian::LittleUInt16_t m_plane;
		rkit::endian::LittleUInt16_t m_texInfo;
	};

	struct BSPLightMapPixel
	{
		uint8_t m_rgb[3] = {};
	};

	struct BSPModel
	{
		rkit::endian::LittleFloat32_t m_mins[3];
		rkit::endian::LittleFloat32_t m_maxs[3];
		rkit::endian::LittleFloat32_t m_origin[3];
		rkit::endian::LittleInt32_t m_headNode;
		rkit::endian::LittleUInt32_t m_firstFace;
		rkit::endian::LittleUInt32_t m_numFaces;
	};

	typedef rkit::endian::LittleInt32_t BSPFaceEdge_t;

	struct BSPHeader
	{
		rkit::endian::LittleUInt32_t m_magic;
		rkit::endian::LittleUInt32_t m_version;

		BSPLump m_lumps[static_cast<size_t>(BSPLumpIndex::kCount)];

		// Anachronox seems to have some extra data of unknown purpose after the header:
		// 01 00 34 12 <32-bit size> 00 00
		// <Data>
		// 02 00 34 12 <32-bit size> 00 00
		// <Data>
		// 03 00 34 12 <32-bit size> 00 00
		// <Data>
		//
		// These seem to be mostly zero fill, although the third occasionally has an ID
		// that may be the username of the last person to edit it?
	};
}

namespace rgame
{
	struct BSPLightMapTreeItem
	{
		static constexpr size_t kInvalid = std::numeric_limits<size_t>::max();

		size_t m_children[2] = { kInvalid, kInvalid };
		size_t m_parent = kInvalid;
		size_t m_faceIndex = kInvalid;
		uint16_t m_x = 0;
		uint16_t m_y = 0;
		uint16_t m_width = 0;
		uint16_t m_height = 0;
		uint16_t m_maxOpenWidth = 0;
		uint16_t m_maxOpenHeight = 0;
	};

	struct BSPLightMapChart
	{
		rkit::Vector<BSPLightMapTreeItem> m_tree;
	};

	class BSPParserImpl
	{
	public:
		bool Parse(BSPParseResult &outResult, rkit::Span<const uint8_t> contents);

	private:
		struct FaceStats
		{
			uint16_t m_lightmapDimensions[2] = {};
			float m_lightmapUVMin[2] = {};
			uint8_t m_numUniqueStyles = 0;
			uint8_t m_numInputStyles = 0;
			uint8_t m_uniqueStyles[4] = {};
			size_t m_lightMapIndex = 0;
		};

		enum class InsertIntoLeafResult
		{
			kFailed,
			kSucceeded,
			kSplit,
		};

		template<class T>
		static bool ReadLump(rkit::ISeekableReadStream &stream, rkit::Vector<T> &items, const bspformat::BSPHeader &header, bspformat::BSPLumpIndex lumpIndex);

		bool CheckNode(int32_t nodeID, size_t minIndex) const;

		template<class T>
		static bool CheckSpan(uint32_t firstValueIndex, uint32_t numValues, const rkit::Vector<T> &vector);

		template<class T>
		static bool CheckItem(uint32_t index, const rkit::Vector<T> &vector);

		rkit::Optional<FaceStats> ComputeFaceStats(const bspformat::BSPFace &face) const;

		static bool BuildLightmapUVs(rkit::Vector<BSPLightMapChart> &charts, rkit::Span<FaceStats> faceStats);
		static bool PutFaceInChart(BSPLightMapChart &chart, size_t faceIndex, rkit::Span<FaceStats> faceStats);
		static InsertIntoLeafResult PutFaceInChartLeaf(BSPLightMapChart &chart, size_t faceIndex, rkit::Span<FaceStats> faceStats, size_t treeNodeIndex);
		static rkit::Pair<uint16_t, uint16_t> ComputeEffectiveSize(const FaceStats &stats);
		static void PropagateOpenSpans(BSPLightMapChart &chart, size_t nodeIndex);
		bool BuildLightMap(BSPGPUData::LightMap &outLightMap, size_t lightMapIndex, rkit::Span<FaceStats> faceStats, const BSPLightMapChart &chart) const;

		static void CopyInitialStyle(BSPGPUData::LightMap &outLightMap, rkit::Span<const bspformat::BSPLightMapPixel> inLightMap, uint16_t outX, uint16_t outY, uint16_t width, uint16_t height);
		static void MergeStyle(BSPGPUData::LightMap &outLightMap, rkit::Span<const bspformat::BSPLightMapPixel> inLightMap, uint16_t outX, uint16_t outY, uint16_t width, uint16_t height);

		BSPModel *m_outModel = nullptr;

		rkit::Vector<bspformat::BSPModel> m_models;
		rkit::Vector<bspformat::BSPNode> m_nodes;
		rkit::Vector<bspformat::BSPTexInfo> m_texInfos;
		rkit::Vector<bspformat::BSPFaceEdge_t> m_faceEdges;
		rkit::Vector<bspformat::BSPFace> m_faces;
		rkit::Vector<bspformat::BSPEdge> m_edges;
		rkit::Vector<bspformat::BSPVertex> m_verts;
		rkit::Vector<bspformat::BSPLeaf> m_leafs;
		rkit::Vector<rkit::endian::LittleUInt16_t> m_leafFaces;
		rkit::Vector<rkit::endian::LittleUInt16_t> m_leafBrushes;
		rkit::Vector<bspformat::BSPPlane> m_planes;
		rkit::Vector<bspformat::BSPBrush> m_brushes;
		rkit::Vector<bspformat::BSPBrushSide> m_brushSides;
		rkit::Vector<bspformat::BSPLightMapPixel> m_lightData;
	};

	bool BSPParserImpl::Parse(BSPParseResult &outResult, rkit::Span<const uint8_t> contents)
	{
		rkit::CBUniquePtr<rkit::ISeekableReadStream> stream = rkit::io::CreateMemoryReadStream(rkit::DefaultMemAllocator::GetCBInstance(), contents);

		bspformat::BSPHeader header;
		if (!stream->ReadOneBinaryTo(header) || header.m_magic.Get() != 0x50534249 || header.m_version.Get() != 38)
			return false;

		if (!ReadLump(*stream, m_models, header, bspformat::BSPLumpIndex::kModels)
			|| !ReadLump(*stream, m_nodes, header, bspformat::BSPLumpIndex::kNodes)
			|| !ReadLump(*stream, m_texInfos, header, bspformat::BSPLumpIndex::kTexInfo)
			|| !ReadLump(*stream, m_faceEdges, header, bspformat::BSPLumpIndex::kFaceEdges)
			|| !ReadLump(*stream, m_faces, header, bspformat::BSPLumpIndex::kFaces)
			|| !ReadLump(*stream, m_edges, header, bspformat::BSPLumpIndex::kEdges)
			|| !ReadLump(*stream, m_verts, header, bspformat::BSPLumpIndex::kVerts)
			|| !ReadLump(*stream, m_leafs, header, bspformat::BSPLumpIndex::kLeafs)
			|| !ReadLump(*stream, m_leafFaces, header, bspformat::BSPLumpIndex::kLeafFaces)
			|| !ReadLump(*stream, m_leafBrushes, header, bspformat::BSPLumpIndex::kLeafBrushes)
			|| !ReadLump(*stream, m_planes, header, bspformat::BSPLumpIndex::kPlanes)
			|| !ReadLump(*stream, m_brushes, header, bspformat::BSPLumpIndex::kBrushes)
			|| !ReadLump(*stream, m_brushSides, header, bspformat::BSPLumpIndex::kBrushSides))
		{
			return false;
		}

		if (!ReadLump(*stream, m_lightData, header, bspformat::BSPLumpIndex::kLightmaps))
		{
			return false;
		}

		for (const bspformat::BSPModel &model : m_models)
		{
			if (!CheckNode(model.m_headNode.Get(), 0)
				|| !CheckSpan(model.m_firstFace.Get(), model.m_numFaces.Get(), m_faces))
				return false;
		}

		for (size_t nodeIndex = 0; nodeIndex < m_nodes.Count(); nodeIndex++)
		{
			const bspformat::BSPNode &node = m_nodes[nodeIndex];

			if (!CheckItem(node.m_plane.Get(), m_planes)
				|| !CheckNode(node.m_front.Get(), nodeIndex + 1)
				|| !CheckNode(node.m_back.Get(), nodeIndex + 1)
				|| !CheckSpan(node.m_firstFace.Get(), node.m_numFaces.Get(), m_faces))
				return false;
		}

		for (const bspformat::BSPFaceEdge_t &faceEdge : m_faceEdges)
		{
			if (!CheckItem(rkit::ToUnsignedAbs<int32_t, uint32_t>(faceEdge.Get()), m_edges))
				return false;
		}

		for (const bspformat::BSPFace &face : m_faces)
		{
			if (!CheckItem(face.m_plane.Get(), m_planes)
				|| !CheckSpan(face.m_firstEdge.Get(), face.m_numEdges.Get(), m_faceEdges)
				|| !CheckItem(face.m_texture.Get(), m_texInfos))
				return false;
		}

		for (const bspformat::BSPEdge &edge : m_edges)
		{
			if (!CheckItem(edge.m_verts[0].Get(), m_verts)
				|| !CheckItem(edge.m_verts[1].Get(), m_verts))
				return false;
		}

		for (const bspformat::BSPLeaf &leaf : m_leafs)
		{
			if (!CheckSpan(leaf.m_firstLeafFace.Get(), leaf.m_numLeafFaces.Get(), m_leafFaces)
				|| !CheckSpan(leaf.m_firstLeafBrush.Get(), leaf.m_numLeafBrushes.Get(), m_leafBrushes))
				return false;
		}

		for (const rkit::endian::LittleUInt16_t &leafFace : m_leafFaces)
		{
			if (!CheckItem(leafFace.Get(), m_faces))
				return false;
		}

		for (const rkit::endian::LittleUInt16_t &leafBrush : m_leafBrushes)
		{
			if (!CheckItem(leafBrush.Get(), m_brushes))
				return false;
		}

		for (const bspformat::BSPBrush &brush : m_brushes)
		{
			if (!CheckSpan(brush.m_firstBrushSide.Get(), brush.m_numBrushSides.Get(), m_brushSides))
				return false;
		}

		for (const bspformat::BSPBrushSide &brushSide : m_brushSides)
		{
			if (!CheckItem(brushSide.m_plane.Get(), m_planes))
				return false;
		}

		// Compute face stats
		rkit::Vector<FaceStats> faceStats;
		faceStats.Resize(m_faces.Count());

		bool anyFailed = false;
		rkit::ProcessParallelSpans(faceStats.ToSpan(), m_faces.ToSpan(), [this, &anyFailed](FaceStats &outStats, const bspformat::BSPFace &inFace)
			{
				if (anyFailed)
					return;

				rkit::Optional<FaceStats> faceStatsOpt = ComputeFaceStats(inFace);
				if (!faceStatsOpt.IsSet())
				{
					anyFailed = true;
					return;
				}

				outStats = faceStatsOpt.Get();
			});

		if (anyFailed)
			return false;

		rkit::Vector<BSPLightMapChart> charts;
		if (!BuildLightmapUVs(charts, faceStats.ToSpan()))
			return false;

		outResult.m_gpuData.m_lightMaps.Resize(charts.Count());

		for (size_t lightMapIndex = 0; lightMapIndex < charts.Count(); lightMapIndex++)
		{
			BSPGPUData::LightMap &outLightMap = outResult.m_gpuData.m_lightMaps[lightMapIndex];

			if (!BuildLightMap(outLightMap, lightMapIndex, faceStats.ToSpan(), charts[lightMapIndex]))
				return false;
		}

		return false;
	}

	template<class T>
	bool BSPParserImpl::ReadLump(rkit::ISeekableReadStream &stream, rkit::Vector<T> &items, const bspformat::BSPHeader &header, bspformat::BSPLumpIndex lumpIndex)
	{
		const bspformat::BSPLump &lump = header.m_lumps[static_cast<size_t>(lumpIndex)];

		if (lump.m_length.Get() % sizeof(T) != 0)
			return false;

		if (!stream.SeekStart(lump.m_offset.Get()))
			return false;

		const size_t numItems = lump.m_length.Get() / sizeof(T);

		items.Resize(numItems);
		if (!stream.ReadAllSpan(items.ToSpan()))
			return false;

		return true;
	}

	bool BSPParserImpl::CheckNode(int32_t nodeID, size_t minIndex) const
	{
		if (nodeID >= 0)
		{
			const size_t absNodeID = static_cast<size_t>(nodeID);
			return absNodeID < m_nodes.Count() && absNodeID >= minIndex;
		}
		else
			return static_cast<size_t>(-(nodeID + 1)) < m_leafs.Count();
	}

	template<class T>
	bool BSPParserImpl::CheckSpan(uint32_t firstValueIndex, uint32_t numValues, const rkit::Vector<T> &vector)
	{
		if (firstValueIndex > vector.Count())
			return false;

		if (vector.Count() - firstValueIndex < numValues)
			return false;

		return true;
	}

	template<class T>
	bool BSPParserImpl::CheckItem(uint32_t index, const rkit::Vector<T> &vector)
	{
		return CheckSpan(index, 1, vector);
	}


	rkit::Optional<BSPParserImpl::FaceStats> BSPParserImpl::ComputeFaceStats(const bspformat::BSPFace &face) const
	{
		FaceStats faceStats = {};
		const rkit::math::SoftFloat80 rcp16(0.0625);

		const bspformat::BSPTexInfo &texInfo = m_texInfos[face.m_texture.Get()];

		if (texInfo.m_flags.Get() & (bspformat::BSPTexInfo::kFlagSky | bspformat::BSPTexInfo::kFlagWater))
			return faceStats;

		for (int i = 0; i < 4; i++)
		{
			if (face.m_lmStyles[i] == 0xff)
				break;

			uint8_t usi = 0;
			for (usi = 0; usi < faceStats.m_numUniqueStyles; usi++)
			{
				if (faceStats.m_uniqueStyles[usi] == face.m_lmStyles[i])
					break;
			}

			if (usi == faceStats.m_numUniqueStyles)
				faceStats.m_uniqueStyles[faceStats.m_numUniqueStyles++] = face.m_lmStyles[i];

			faceStats.m_numInputStyles++;
		}

		if (faceStats.m_numUniqueStyles == 0)
			return faceStats;

		const uint32_t firstEdge = face.m_firstEdge.Get();
		const uint32_t numEdges = face.m_numEdges.Get();

		rkit::math::SoftFloat32 extMin[2];
		rkit::math::SoftFloat32 extMax[2];

		// qrad3 used x87 ops with 80-bit intermediates and we need to exactly
		// reproduce the rounding behavior here to get accurate lightmap resolutions.
		// The intermediate values are intentionally truncated to Float32.
		for (size_t edgeIndex = 0; edgeIndex < numEdges; edgeIndex++)
		{
			int32_t edge = m_faceEdges[edgeIndex + firstEdge].Get();

			uint8_t edgeVertIndex = 0;

			if (edge >= 0)
				edgeVertIndex = 0;
			else
			{
				edge = -edge;
				edgeVertIndex = 1;
			}

			const uint16_t vertIndex = m_edges[edge].m_verts[edgeVertIndex].Get();

			const bspformat::BSPVertex &vert = m_verts[vertIndex];

			for (int axis = 0; axis < 2; axis++)
			{
				const rkit::math::SoftFloat32 vert0 = rkit::math::SoftFloat32::FromBits(vert.x.GetBits());
				const rkit::math::SoftFloat32 vert1 = rkit::math::SoftFloat32::FromBits(vert.y.GetBits());
				const rkit::math::SoftFloat32 vert2 = rkit::math::SoftFloat32::FromBits(vert.z.GetBits());

				const rkit::math::SoftFloat32 vec0bits = rkit::math::SoftFloat32::FromBits(texInfo.m_uvVectors[axis][0].GetBits());
				const rkit::math::SoftFloat32 vec1bits = rkit::math::SoftFloat32::FromBits(texInfo.m_uvVectors[axis][1].GetBits());
				const rkit::math::SoftFloat32 vec2bits = rkit::math::SoftFloat32::FromBits(texInfo.m_uvVectors[axis][2].GetBits());
				const rkit::math::SoftFloat32 vec3bits = rkit::math::SoftFloat32::FromBits(texInfo.m_uvVectors[axis][3].GetBits());

				const rkit::math::SoftFloat32 v = (rkit::math::SoftFloat80(vert0) * vec0bits
					+ rkit::math::SoftFloat80(vert1) * vec1bits
					+ rkit::math::SoftFloat80(vert2) * vec2bits
					+ vec3bits).ToFloat32();

				if (edgeIndex == 0 || v < extMin[axis])
					extMin[axis] = v;
				if (edgeIndex == 0 || v > extMax[axis])
					extMax[axis] = v;
			}
		}

		for (int axis = 0; axis < 2; axis++)
		{
			const rkit::math::SoftFloat80 lightmapMinF80 = (extMin[axis].ToFloat80() * rcp16).Floor();
			const rkit::math::SoftFloat80 lightmapMaxF80 = (extMax[axis].ToFloat80() * rcp16).Ceil();

			const int64_t intMin = lightmapMinF80.ToInt64();
			const int64_t intMax = lightmapMaxF80.ToInt64();

			if (intMax < intMin)
			{
				LogError(u8"Invalid lightmap dimensions");
				return rkit::Optional<BSPParserImpl::FaceStats>();
			}

			constexpr uint16_t maxDimension = 1024;
			int64_t maxOfIntMax = std::numeric_limits<int64_t>::max();
			if (intMin < std::numeric_limits<int64_t>::max() - static_cast<int64_t>(maxDimension) + 1)
			{
				maxOfIntMax = intMin + maxDimension - 1;
			}

			if (intMax > maxOfIntMax)
			{
				LogError(u8"Invalid lightmap dimensions");
				return rkit::Optional<BSPParserImpl::FaceStats>();
			}

			faceStats.m_lightmapDimensions[axis] = static_cast<uint16_t>(intMax - intMin + 1);
			faceStats.m_lightmapUVMin[axis] = lightmapMinF80.ToSingle();
		}

		return faceStats;
	}

	bool BSPParserImpl::BuildLightmapUVs(rkit::Vector<BSPLightMapChart> &charts, rkit::Span<FaceStats> faceStats)
	{
		size_t firstFace = 0;

		while (firstFace < faceStats.Count())
		{
			uint64_t totalTexels = 0;
			for (size_t fi = firstFace; fi < faceStats.Count(); fi++)
			{
				const FaceStats &fs = faceStats[fi];
				const uint64_t faceTexels = static_cast<uint64_t>(fs.m_numUniqueStyles) * fs.m_lightmapDimensions[0] * fs.m_lightmapDimensions[1];
				if (!rkit::SafeAdd(totalTexels, totalTexels, faceTexels))
					return false;
			}

			constexpr size_t kMaxEnlargeIteration = 10;

			uint16_t lightMapWidth = 128;
			uint16_t lightMapHeight = 128;
			size_t enlargeIteration = 0;

			auto computeEnlargedWidth = [&enlargeIteration, &lightMapWidth]() -> uint16_t
				{
					return lightMapWidth << (enlargeIteration / 2);
				};

			auto computeEnlargedHeight = [&enlargeIteration, &lightMapHeight]() -> uint16_t
				{
					return lightMapHeight << ((enlargeIteration + 1) / 2);
				};

			size_t lastIncludedFace = 0;

			// Try to enlarge enough to fit all remaining texels
			while (enlargeIteration < kMaxEnlargeIteration)
			{
				const uint16_t ew = computeEnlargedWidth();
				const uint16_t eh = computeEnlargedHeight();

				if (static_cast<uint64_t>(ew) * eh < totalTexels)
					enlargeIteration++;
				else
					break;
			}

			for (;;)
			{
				lastIncludedFace = 0;
				BSPLightMapChart chart;

				{
					BSPLightMapTreeItem baseItem;
					baseItem.m_width = computeEnlargedWidth();
					baseItem.m_height = computeEnlargedHeight();
					baseItem.m_maxOpenWidth = baseItem.m_width;
					baseItem.m_maxOpenHeight = baseItem.m_height;

					chart.m_tree.Append(baseItem);
				}

				while (lastIncludedFace < faceStats.Count())
				{
					if (!PutFaceInChart(chart, lastIncludedFace, faceStats))
						break;

					lastIncludedFace++;
				}

				if (lastIncludedFace == faceStats.Count() || enlargeIteration == kMaxEnlargeIteration)
				{
					firstFace = lastIncludedFace;
					charts.Append(std::move(chart));
					break;
				}

				enlargeIteration++;
			}
		}

		return true;
	}

	bool BSPParserImpl::PutFaceInChart(BSPLightMapChart &chart, size_t faceIndex, rkit::Span<FaceStats> faceStats)
	{
		// https://blackpawn.com/texts/lightmaps/
		rkit::Vector<size_t> insertRetryStack;

		const FaceStats &stats = faceStats[faceIndex];
		if (stats.m_lightmapDimensions[0] == 0 || stats.m_lightmapDimensions[1] == 0)
			return true;

		rkit::Pair<uint16_t, uint16_t> realDimensions = ComputeEffectiveSize(stats);

		size_t currentNode = 0;
		for (;;)
		{
			bool popRetryStack = false;
			BSPLightMapTreeItem &node = chart.m_tree[currentNode];

			if (node.m_maxOpenWidth < realDimensions.First() || node.m_maxOpenHeight < realDimensions.Second())
			{
				// Doesn't fit
				popRetryStack = true;
			}
			else if (node.m_children[0] != BSPLightMapTreeItem::kInvalid)
			{
				// Not a leaf, check children
				insertRetryStack.Append(node.m_children[1]);
				currentNode = node.m_children[0];
			}
			else
			{
				InsertIntoLeafResult insertResult = PutFaceInChartLeaf(chart, faceIndex, faceStats, currentNode);

				if (insertResult == InsertIntoLeafResult::kSucceeded)
				{
					BSPLightMapTreeItem &insertItem = chart.m_tree[currentNode];
					insertItem.m_faceIndex = faceIndex;
					insertItem.m_maxOpenWidth = 0;
					insertItem.m_maxOpenHeight = 0;

					if (currentNode != 0)
						PropagateOpenSpans(chart, insertItem.m_parent);

					return true;
				}
				else if (insertResult == InsertIntoLeafResult::kSplit)
					currentNode = chart.m_tree[currentNode].m_children[0];
				else //if (insertResult == InsertIntoLeafResult::kFailed)
					popRetryStack = true;
			}

			if (popRetryStack)
			{
				if (insertRetryStack.Count() == 0)
					return false;

				currentNode = insertRetryStack.Last();
				insertRetryStack.ShrinkToSize(insertRetryStack.Count() - 1);
			}
		}
	}

	BSPParserImpl::InsertIntoLeafResult BSPParserImpl::PutFaceInChartLeaf(BSPLightMapChart &chart, size_t faceIndex, rkit::Span<FaceStats> faceStats, size_t treeNodeIndex)
	{
		BSPLightMapTreeItem *currentItem = &chart.m_tree[treeNodeIndex];

		// Already occupied
		if (currentItem->m_faceIndex != BSPLightMapTreeItem::kInvalid)
			return InsertIntoLeafResult::kFailed;

		rkit::Pair<uint16_t, uint16_t> realDimensions = ComputeEffectiveSize(faceStats[faceIndex]);

		if (currentItem->m_width == realDimensions.First() && currentItem->m_height == realDimensions.Second())
		{
			// Insert in place
			return InsertIntoLeafResult::kSucceeded;
		}
		else
		{
			// Split the node
			const size_t insertPosition = chart.m_tree.Count();
			currentItem->m_children[0] = insertPosition;
			currentItem->m_children[1] = insertPosition + 1;

			const uint16_t dw = currentItem->m_width - realDimensions.First();
			const uint16_t dh = currentItem->m_height - realDimensions.Second();

			BSPLightMapTreeItem c0;
			c0.m_x = currentItem->m_x;
			c0.m_y = currentItem->m_y;
			c0.m_width = currentItem->m_width;
			c0.m_height = currentItem->m_height;
			c0.m_maxOpenWidth = c0.m_width;
			c0.m_maxOpenHeight = c0.m_height;
			c0.m_parent = treeNodeIndex;

			BSPLightMapTreeItem c1 = c0;

			if (dw > dh)
			{
				// Split on the horizontal axis
				c0.m_width = realDimensions.First();
				c1.m_x += realDimensions.First();
				c1.m_width -= realDimensions.First();

				c0.m_maxOpenWidth = c0.m_width;
				c1.m_maxOpenWidth = c1.m_width;
			}
			else
			{
				// Split on the vertical axis
				c0.m_height = realDimensions.Second();
				c1.m_y += realDimensions.Second();
				c1.m_height -= realDimensions.Second();

				c0.m_maxOpenHeight = c0.m_height;
				c1.m_maxOpenHeight = c1.m_height;
			}

			chart.m_tree.Append(c0);
			chart.m_tree.Append(c1);

			PropagateOpenSpans(chart, treeNodeIndex);

			return InsertIntoLeafResult::kSplit;
		}
	}

	rkit::Pair<uint16_t, uint16_t> BSPParserImpl::ComputeEffectiveSize(const FaceStats &stats)
	{
		return rkit::Pair<uint16_t, uint16_t>(stats.m_lightmapDimensions[0], stats.m_lightmapDimensions[1] * stats.m_numUniqueStyles);
	}

	void BSPParserImpl::PropagateOpenSpans(BSPLightMapChart &chart, size_t nodeIndex)
	{
		for (;;)
		{
			BSPLightMapTreeItem &item = chart.m_tree[nodeIndex];
			RKIT_ASSERT(item.m_children[0] != BSPLightMapTreeItem::kInvalid);
			RKIT_ASSERT(item.m_children[1] != BSPLightMapTreeItem::kInvalid);

			const BSPLightMapTreeItem &child0 = chart.m_tree[item.m_children[0]];
			const BSPLightMapTreeItem &child1 = chart.m_tree[item.m_children[1]];

			const uint16_t w = rkit::Max(child0.m_maxOpenWidth, child1.m_maxOpenWidth);
			const uint16_t h = rkit::Max(child0.m_maxOpenHeight, child1.m_maxOpenHeight);

			if (w != item.m_maxOpenWidth || h != item.m_maxOpenHeight)
			{
				item.m_maxOpenWidth = w;
				item.m_maxOpenHeight = h;

				if (nodeIndex == 0)
					break;
				else
					nodeIndex = item.m_parent;
			}
			else
				break;
		}
	}

	bool BSPParserImpl::BuildLightMap(BSPGPUData::LightMap &outLightMap, size_t lightMapIndex, rkit::Span<FaceStats> allFaceStats, const BSPLightMapChart &chart) const
	{
		outLightMap.m_width = chart.m_tree[0].m_width;
		outLightMap.m_height = chart.m_tree[0].m_height;

		const uint32_t numPixels = static_cast<uint32_t>(outLightMap.m_width) * outLightMap.m_height;

		outLightMap.m_data.Resize(numPixels);

		for (const BSPLightMapTreeItem &treeItem : chart.m_tree)
		{
			if (treeItem.m_faceIndex == BSPLightMapTreeItem::kInvalid)
				continue;

			FaceStats &faceStats = allFaceStats[treeItem.m_faceIndex];
			faceStats.m_lightMapIndex = lightMapIndex;

			const uint16_t subMapWidth = faceStats.m_lightmapDimensions[0];
			const uint16_t subMapHeight = faceStats.m_lightmapDimensions[1];

			RKIT_ASSERT(subMapWidth == treeItem.m_width);
			RKIT_ASSERT(subMapHeight == treeItem.m_height);

			const uint32_t numInPixelsPerStyle = static_cast<uint32_t>(subMapWidth) * subMapHeight;
			const uint64_t numInPixels = static_cast<uint64_t>(numInPixelsPerStyle) * faceStats.m_numInputStyles;

			const bspformat::BSPFace &face = m_faces[treeItem.m_faceIndex];

			if (face.m_lightmapDataPos.Get() % 3 != 0)
				return false;

			const size_t inDataPos = face.m_lightmapDataPos.Get() / 3;
			if (inDataPos > m_lightData.Count() || m_lightData.Count() - inDataPos < numInPixels)
				return false;

			const rkit::Span<const bspformat::BSPLightMapPixel> faceLMData = m_lightData.ToSpan().SubSpan(inDataPos, static_cast<size_t>(numInPixels));

			for (size_t uniqueStyleIndex = 0; uniqueStyleIndex < faceStats.m_numUniqueStyles; uniqueStyleIndex++)
			{
				const uint8_t style = faceStats.m_uniqueStyles[uniqueStyleIndex];
				const uint16_t adjustedY = static_cast<uint16_t>(treeItem.m_y + subMapHeight * uniqueStyleIndex);

				size_t numStyleMatches = 0;
				for (size_t inStyleIndex = 0; inStyleIndex < faceStats.m_numInputStyles; inStyleIndex++)
				{
					if (face.m_lmStyles[inStyleIndex] != style)
						continue;

					const rkit::Span<const bspformat::BSPLightMapPixel> styleInLMData = faceLMData.SubSpan(numInPixelsPerStyle * inStyleIndex, numInPixelsPerStyle);

					numStyleMatches++;

					if (numStyleMatches == 1)
						CopyInitialStyle(outLightMap, styleInLMData, treeItem.m_x, adjustedY, subMapWidth, subMapHeight);
					else
						MergeStyle(outLightMap, styleInLMData, treeItem.m_x, adjustedY, subMapWidth, subMapHeight);
				}
			}
		}

		return true;
	}

	void BSPParserImpl::CopyInitialStyle(BSPGPUData::LightMap &outLightMap, rkit::Span<const bspformat::BSPLightMapPixel> inLightMap, uint16_t outX, uint16_t outY, uint16_t width, uint16_t height)
	{
		const rkit::Span<BSPGPUData::LightMapPixel> outDataSpan = outLightMap.m_data.ToSpan();

		const size_t outPitch = outLightMap.m_width;
		const size_t inPitch = width;

		const size_t outBase = outX + outY * outPitch;

		for (size_t row = 0; row < height; row++)
		{
			rkit::Span<const bspformat::BSPLightMapPixel> inRowSpan = inLightMap.SubSpan(row * inPitch, width);
			rkit::Span<BSPGPUData::LightMapPixel> outRowSpan = outDataSpan.SubSpan(outBase + row * outPitch, width);

			for (size_t col = 0; col < width; col++)
			{
				const bspformat::BSPLightMapPixel &inPixel = inRowSpan[col];
				BSPGPUData::LightMapPixel &outPixel = outRowSpan[col];

				outPixel.m_r = inPixel.m_rgb[0];
				outPixel.m_g = inPixel.m_rgb[1];
				outPixel.m_b = inPixel.m_rgb[2];
				outPixel.m_a = 0xff;
			}
		}
	}

	void BSPParserImpl::MergeStyle(BSPGPUData::LightMap &outLightMap, rkit::Span<const bspformat::BSPLightMapPixel> inLightMap, uint16_t outX, uint16_t outY, uint16_t width, uint16_t height)
	{
		const rkit::Span<BSPGPUData::LightMapPixel> outDataSpan = outLightMap.m_data.ToSpan();

		const size_t outPitch = outLightMap.m_width;
		const size_t inPitch = width;

		const size_t outBase = outX + outY * outPitch;

		for (size_t row = 0; row < height; row++)
		{
			rkit::Span<const bspformat::BSPLightMapPixel> inRowSpan = inLightMap.SubSpan(row * inPitch, width);
			rkit::Span<BSPGPUData::LightMapPixel> outRowSpan = outDataSpan.SubSpan(outBase + row * outPitch, width);

			for (size_t col = 0; col < width; col++)
			{
				const bspformat::BSPLightMapPixel &inPixel = inRowSpan[col];
				BSPGPUData::LightMapPixel &outPixel = outRowSpan[col];

				if (inPixel.m_rgb[0] != 0 || inPixel.m_rgb[1] != 0 || inPixel.m_rgb[2] != 0)
				{
					float amplitude[3] =
					{
						static_cast<float>(outPixel.m_r),
						static_cast<float>(outPixel.m_g),
						static_cast<float>(outPixel.m_b)
					};

					float alphaMultiplier = 1.0f + static_cast<float>(0xff - outPixel.m_a) * BSPGPUData::LightMapPixel::kAlphaAmplitudeMultiplier;

					float maxAmplitude = 0.f;
					for (int channel = 0; channel < 3; channel++)
					{
						amplitude[channel] = amplitude[channel] * alphaMultiplier + inPixel.m_rgb[channel];
						maxAmplitude = rkit::Max(amplitude[channel], maxAmplitude);
					}

					if (maxAmplitude > 255.0f)
					{
						float expAdjustment = ((maxAmplitude / 255.0f) - 1.0f) / (BSPGPUData::LightMapPixel::kMaxAmplitude - 1.0f);
						expAdjustment *= 255.0f;
						expAdjustment = ceilf(expAdjustment);

						if (expAdjustment > 255.0f)
							expAdjustment = 255.0f;

						float newAlphaMultiplier = 1.0f + expAdjustment * BSPGPUData::LightMapPixel::kAlphaAmplitudeMultiplier;

						for (int channel = 0; channel < 3; channel++)
						{
							float newAmplitude = floorf(amplitude[channel] / newAlphaMultiplier + 0.5f);
							amplitude[channel] = rkit::Max(0.f, rkit::Min(255.f, newAmplitude));
						}

						outPixel.m_a = 0xff - static_cast<uint8_t>(expAdjustment);
					}

					outPixel.m_r = static_cast<uint8_t>(amplitude[0]);
					outPixel.m_g = static_cast<uint8_t>(amplitude[1]);
					outPixel.m_b = static_cast<uint8_t>(amplitude[2]);
				}
			}
		}
	}

	rkit::Optional<BSPParseResult> BSPParser::ParseModel(rkit::Span<const uint8_t> contents)
	{
		BSPParseResult result;
		BSPParserImpl parser;

		if (parser.Parse(result, contents))
			return result;

		return rkit::Optional<BSPParseResult>();
	}
}
