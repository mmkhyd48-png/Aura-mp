#include "PathNodes.h"
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <memory>
#include <cstddef>

bool PathData::load(const std::string &dir)
{
	bool any = false;
	for(auto& area:areas)area=PathArea{};
	size_t node_total=0,link_total=0;
	for (int a = 0; a < 64; a++) {
		FILE *f = std::fopen((dir + "/nodes" + std::to_string(a) + ".dat").c_str(), "rb");
		if (!f)
			f = std::fopen((dir + "/NODES" + std::to_string(a) + ".DAT").c_str(), "rb");
		if (!f)
			continue;
		const auto close_file=[](FILE* handle){std::fclose(handle);};
		std::unique_ptr<FILE,decltype(close_file)> file(f,close_file);
		PathArea &ar = areas[a];
		int hdr[5];
		if (std::fread(hdr, 4, 5, f) != 5) return false;
		ar.numNodes = hdr[0]; ar.numVehicleNodes = hdr[1]; ar.numPedNodes = hdr[2]; ar.numCarLinks = hdr[3]; ar.numAddresses = hdr[4];
		if (ar.numNodes < 0 || ar.numNodes > 100000 || ar.numVehicleNodes < 0 ||
            ar.numPedNodes < 0 || ar.numVehicleNodes > ar.numNodes ||
            ar.numPedNodes != ar.numNodes-ar.numVehicleNodes ||
            ar.numCarLinks < 0 || ar.numCarLinks > 100000 ||
            ar.numAddresses < 0 || ar.numAddresses > 200000) return false;
        node_total += static_cast<size_t>(ar.numNodes);
        link_total += static_cast<size_t>(ar.numAddresses)+192;
        if (node_total>250000 || link_total>600000) return false;
        const auto expected=20ull+28ull*ar.numNodes+14ull*ar.numCarLinks+
            4ull*(ar.numAddresses+192)+2ull*ar.numAddresses+2ull*(ar.numAddresses+192);
        if (std::fseek(f,0,SEEK_END)!=0) return false;
        const long length=std::ftell(f);
        if (length<0 || static_cast<unsigned long long>(length)<expected ||
            static_cast<unsigned long long>(length)-expected>=2048 ||
            std::fseek(f,20,SEEK_SET)!=0) return false;
        ar.nodes.reserve(ar.numNodes);
		for (int i = 0; i < ar.numNodes; i++) {
			uint8_t r[28];
			if (std::fread(r, 1, 28, f) != 28) return false;
			int16_t p[3]; std::memcpy(p, r + 8, 6);
			PathNode n;
			n.x = p[0] / 8.0f; n.y = p[1] / 8.0f; n.z = p[2] / 8.0f;
			std::memcpy(&n.baseLinkId, r + 16, 2);
			std::memcpy(&n.areaId, r + 18, 2);
			std::memcpy(&n.nodeId, r + 20, 2);
			n.width = r[22];
			uint32_t fl; std::memcpy(&fl, r + 24, 4);
			n.numLinks = fl & 0xF; n.deadEnd = fl >> 4 & 1; n.switchedOff = fl >> 5 & 1; n.roadBlock = fl >> 6 & 1; n.water = fl >> 7 & 1;
			n.notHighway = fl >> 12 & 1; n.highway = fl >> 13 & 1;
			n.spawnProbability = fl >> 16 & 0xF; n.behaviourType = fl >> 20 & 0xF;
			n.vehicle = i < ar.numVehicleNodes;
			ar.nodes.push_back(n);
		}
		ar.carLinks.reserve(ar.numCarLinks);
		for (int i = 0; i < ar.numCarLinks; i++) {
			uint8_t r[14];
			if (std::fread(r, 1, 14, f) != 14) return false;
			int16_t px, py; std::memcpy(&px, r, 2); std::memcpy(&py, r + 2, 2);
			CarPathLink l;
			l.x = px / 8.0f; l.y = py / 8.0f;
			std::memcpy(&l.attachedTo.area, r + 4, 2); std::memcpy(&l.attachedTo.node, r + 6, 2);   // CNodeAddress { m_wAreaId, m_wNodeId }
			l.dirX = (int8_t)r[8] / 100.0f; l.dirY = (int8_t)r[9] / 100.0f;
			l.width = (int8_t)r[10] / 16.0f;
			l.oppositeLanes = r[11] & 7; l.sameLanes = r[11] >> 3 & 7; l.trafficLightDir = r[11] >> 6 & 1;
			uint16_t w; std::memcpy(&w, r + 12, 2); l.trafficLightState = w & 3;
			ar.carLinks.push_back(l);
		}
		const int total = ar.numAddresses + 192;   // + NUM_DYNAMIC_LINKS_PER_AREA * 12 (verified against file sizes)
		ar.links.resize(total);
        if (std::fread(ar.links.data(),4,total,f)!=static_cast<size_t>(total)) return false;
        ar.naviLinks.resize(ar.numAddresses);
        if (std::fread(ar.naviLinks.data(),2,ar.numAddresses,f)!=static_cast<size_t>(ar.numAddresses)) return false;
        ar.linkLengths.resize(total);
        ar.intersections.resize(total);
        if (std::fread(ar.linkLengths.data(),1,total,f)!=static_cast<size_t>(total) ||
            std::fread(ar.intersections.data(),1,total,f)!=static_cast<size_t>(total)) return false;
		any = true;
	}
	return any;
}

size_t PathData::totalNodes() const
{
	size_t t = 0;
	for (const PathArea &a : areas) t += a.nodes.size();
	return t;
}
