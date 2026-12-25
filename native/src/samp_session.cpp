#include "aura/samp_session.hpp"
#include "aura/samp_compressed_string.hpp"

#include <cmath>
#include <algorithm>
#include <cstring>
#include <limits>
#include <charconv>
#include <random>
#include <stdexcept>
#include <string>

namespace aura {
namespace {
constexpr std::uint8_t connected_min = 0x80;
constexpr std::uint8_t connected_max = 0x8f;
constexpr std::uint8_t connection_accepted = 0x10;
constexpr std::uint8_t ack = 0xc0;
constexpr std::uint8_t nack = 0xa0;
constexpr std::uint8_t rpc_marker = 0x01;

void put_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
}
void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}
std::uint32_t get_u24(const std::vector<std::uint8_t>& packet) {
    return static_cast<std::uint32_t>(packet[1]) |
           (static_cast<std::uint32_t>(packet[2]) << 8) |
           (static_cast<std::uint32_t>(packet[3]) << 16);
}
std::uint32_t get_u32(const std::vector<std::uint8_t>& data, std::size_t offset) {
    return static_cast<std::uint32_t>(data[offset]) |
           (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(data[offset + 3]) << 24);
}
std::uint16_t get_u16(const std::vector<std::uint8_t>& data, std::size_t offset) {
    return static_cast<std::uint16_t>(data[offset] | (data[offset + 1] << 8));
}
float get_float(const std::vector<std::uint8_t>& data, std::size_t offset) {
    std::uint32_t bits = get_u32(data, offset);
    float value = 0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
}

SampSessionCodec::SampSessionCodec(std::uint16_t mtu) : mtu_(mtu) {
    if (mtu < 576 || mtu > 1492) throw std::invalid_argument("Invalid RakNet MTU");
}

std::vector<std::uint8_t> SampSessionCodec::encode_reliable(
    std::uint32_t sequence, const SampRpcMessage& rpc) const {
    if (rpc.payload.size() > mtu_ - 12 || rpc.id == 0xff)
        throw std::invalid_argument("RPC exceeds negotiated MTU");
    std::vector<std::uint8_t> body{rpc_marker, rpc.id};
    body.insert(body.end(), rpc.payload.begin(), rpc.payload.end());
    return frame(sequence, body);
}

std::vector<std::uint8_t> SampSessionCodec::encode_foot_sync(
    std::uint32_t sequence, const SampFootSync& sync) const {
    const auto body = encode_samp_foot_sync(sync);
    if (body.empty() || body.size() + 7 > mtu_) return {};
    return frame(sequence, body);
}

std::vector<std::uint8_t> SampSessionCodec::encode_vehicle_sync(
    std::uint32_t sequence, const SampVehicleSync& sync) const {
    const auto body = encode_samp_vehicle_sync(sync);
    if (body.empty() || body.size() + 7 > mtu_) return {};
    return frame(sequence, body);
}

std::vector<std::uint8_t> SampSessionCodec::encode_passenger_sync(
    std::uint32_t sequence, const SampPassengerSync& sync) const {
    const auto body = encode_samp_passenger_sync(sync);
    if (body.empty() || body.size() + 7 > mtu_) return {};
    return frame(sequence, body);
}

std::vector<std::uint8_t> SampSessionCodec::frame(
    std::uint32_t sequence, const std::vector<std::uint8_t>& body) const {
    std::vector<std::uint8_t> packet{0x84};
    packet.push_back(static_cast<std::uint8_t>(sequence));
    packet.push_back(static_cast<std::uint8_t>(sequence >> 8));
    packet.push_back(static_cast<std::uint8_t>(sequence >> 16));
    packet.push_back(0x00); // reliability and split flags
    put_u16(packet, static_cast<std::uint16_t>(body.size() * 8));
    packet.insert(packet.end(), body.begin(), body.end());
    return packet;
}

std::vector<std::uint8_t> SampSessionCodec::encode_ack(std::uint32_t sequence) {
    return {0xc0, 1, 0, 1, static_cast<std::uint8_t>(sequence),
            static_cast<std::uint8_t>(sequence >> 8), static_cast<std::uint8_t>(sequence >> 16)};
}

SampPacketEvent SampSessionCodec::decode(const std::vector<std::uint8_t>& packet) {
    SampPacketEvent event;
    if (packet.empty() || packet.size() > mtu_) { event.kind = SampPacketKind::malformed; return event; }
    if (packet[0] == connection_accepted) {
        event.kind = packet.size() >= 26 ? SampPacketKind::connection_accepted
                                         : SampPacketKind::malformed;
        return event;
    }
    if (packet[0] == ack || packet[0] == nack) {
        event.kind = packet.size() >= 7 ? (packet[0] == ack ? SampPacketKind::ack
                                                            : SampPacketKind::nack)
                                       : SampPacketKind::malformed;
        if (event.kind != SampPacketKind::malformed && packet[1] == 1 && packet[2] == 0 && packet[3] == 1)
            event.sequence = static_cast<std::uint32_t>(packet[4]) |
                (static_cast<std::uint32_t>(packet[5]) << 8) |
                (static_cast<std::uint32_t>(packet[6]) << 16);
        else if (event.kind != SampPacketKind::malformed) event.kind = SampPacketKind::malformed;
        return event;
    }
    if (packet[0] < connected_min || packet[0] > connected_max || packet.size() < 10) {
        event.kind = SampPacketKind::ignored;
        return event;
    }
    event.sequence = get_u24(packet);
    if (packet[4] != 0x00) { event.kind = SampPacketKind::malformed; return event; }
    const auto bit_length = static_cast<std::uint16_t>(packet[5] | (packet[6] << 8));
    const auto body_size = (bit_length + 7) / 8;
    if (body_size < 2 || body_size > packet.size() - 7) {
        event.kind = SampPacketKind::malformed;
        return event;
    }
    const auto is_newer = [sequence = event.sequence](std::uint32_t previous) {
        const auto delta = (sequence - previous) & 0xffffff;
        return delta != 0 && delta < 0x800000;
    };
    if (packet[7] == samp_vehicle_sync_id) {
        if (received_any_ && !is_newer(highest_received_)) return event;
        event.vehicle_movement = decode_samp_vehicle_sync(packet.data() + 7, bit_length);
        if (!event.vehicle_movement) { event.kind = SampPacketKind::malformed; return event; }
        event.kind = SampPacketKind::vehicle_sync;
        highest_received_ = event.sequence;
        received_any_ = true;
    } else if (packet[7] == samp_passenger_sync_id) {
        if (received_any_ && !is_newer(highest_received_)) return event;
        event.passenger_movement = decode_samp_passenger_sync(packet.data() + 7, bit_length);
        if (!event.passenger_movement) { event.kind = SampPacketKind::malformed; return event; }
        event.kind = SampPacketKind::passenger_sync;
        highest_received_ = event.sequence;
        received_any_ = true;
    } else if (packet[7] == samp_foot_sync_id) {
        // Movement can arrive ahead of an RPC in a lower-numbered datagram.
        if (last_movement_sequence_ && !is_newer(*last_movement_sequence_)) return event;
        event.movement = decode_samp_foot_sync(packet.data() + 7, bit_length);
        if (!event.movement) { event.kind = SampPacketKind::malformed; return event; }
        event.kind = SampPacketKind::foot_sync;
        last_movement_sequence_ = event.sequence;
    } else if (packet[7] == rpc_marker && bit_length >= 16) {
        if (received_any_ && !is_newer(highest_received_)) return event;
        event.kind = SampPacketKind::rpc;
        event.rpc.id = packet[8];
        event.rpc.payload.assign(packet.begin() + 9, packet.begin() + 7 + body_size);
        event.rpc.payload_bits = bit_length - 16;
        SampModelRequest model{}; SampModelUrl url{};
        if (decode_samp_model_request(event.rpc, model)) event.model_request = model;
        if (decode_samp_model_url(event.rpc, url)) event.model_url = std::move(url);
        highest_received_ = event.sequence;
        received_any_ = true;
    }
    return event;
}

std::vector<std::uint8_t> encode_samp_login(const char* nickname,
                                             std::uint32_t challenge,
                                             std::uint32_t client_version,
                                             const char* version_string,
                                             const char* key) {
    if (nickname == nullptr || std::strlen(nickname) < 3 || std::strlen(nickname) > 24)
        throw std::invalid_argument("Invalid SA-MP nickname");
    std::vector<std::uint8_t> payload;
    put_u32(payload, client_version);
    payload.push_back(1); // SA-MP client mod marker
    payload.push_back(static_cast<std::uint8_t>(std::strlen(nickname)));
    payload.insert(payload.end(), nickname, nickname + std::strlen(nickname));
    put_u32(payload, challenge);
    if (key == nullptr || version_string == nullptr || std::strlen(key) > 16 || std::strlen(version_string) > 16)
        throw std::invalid_argument("Invalid SA-MP client metadata");
    payload.push_back(static_cast<std::uint8_t>(std::strlen(key)));
    payload.insert(payload.end(), key, key + std::strlen(key));
    payload.push_back(static_cast<std::uint8_t>(std::strlen(version_string)));
    payload.insert(payload.end(), version_string, version_string + std::strlen(version_string));
    return payload;
}

bool decode_samp_player_spawn(const SampRpcMessage& rpc, SampPlayerSpawn& spawn) {
    if (rpc.id != 32 || (rpc.payload.size() != 50 && rpc.payload.size() != 54)) return false;
    spawn.player_id = get_u16(rpc.payload, 0);
    spawn.team = rpc.payload[2];
    spawn.skin = get_u32(rpc.payload, 3);
    std::size_t offset = 7;
    if (rpc.payload.size() == 54) { spawn.custom_skin = get_u32(rpc.payload, offset); offset += 4; }
    spawn.position = {get_float(rpc.payload, offset), get_float(rpc.payload, offset + 4), get_float(rpc.payload, offset + 8)};
    spawn.yaw = get_float(rpc.payload, offset + 12);
    return std::all_of(spawn.position.begin(), spawn.position.end(),
                       [](double value) { return std::isfinite(value); }) &&
           std::isfinite(spawn.yaw);
}

bool decode_samp_model_request(const SampRpcMessage& rpc, SampModelRequest& m) {
    if (rpc.id != 179 || rpc.payload.size() != 39) return false;
    const auto& p=rpc.payload; std::size_t o=0;
    m.pool_id=get_u32(p,o); o+=4; m.count=static_cast<std::int32_t>(get_u32(p,o)); o+=4;
    m.type=p[o++]; m.virtual_world=static_cast<std::int32_t>(get_u32(p,o)); o+=4;
    m.base_id=static_cast<std::int32_t>(get_u32(p,o)); o+=4; m.new_id=static_cast<std::int32_t>(get_u32(p,o)); o+=4;
    m.dff_checksum=get_u32(p,o); o+=4; m.txd_checksum=get_u32(p,o); o+=4; m.dff_size=get_u32(p,o); o+=4; m.txd_size=get_u32(p,o); o+=4;
    m.time_on=p[o++]; m.time_off=p[o++]; return m.dff_size>0 && m.txd_size>0 && m.dff_size<=64*1024*1024 && m.txd_size<=64*1024*1024;
}
bool decode_samp_model_url(const SampRpcMessage& rpc, SampModelUrl& m) {
    if (rpc.id != 183 || rpc.payload.size()<6 || rpc.payload[0]!=6) return false;
    m.file_type=rpc.payload[1]; m.checksum=get_u32(rpc.payload,2); const auto n=rpc.payload[6];
    if (n==0 || n>255 || rpc.payload.size()!=7+n) return false;
    m.url.assign(reinterpret_cast<const char*>(rpc.payload.data()+7), n); return true;
}
bool decode_samp_object(const SampRpcMessage& rpc, SampObjectUpdate& o) {
    if (rpc.id != 44 || rpc.payload.size() < 35) return false;
    o.id=get_u16(rpc.payload,0); o.model=static_cast<std::int32_t>(get_u32(rpc.payload,2));
    for (unsigned i=0;i<3;++i) o.position[i]=get_float(rpc.payload,6+i*4);
    for (unsigned i=0;i<3;++i) o.rotation[i]=get_float(rpc.payload,18+i*4);
    o.draw_distance=get_float(rpc.payload,30);
    for (float angle:o.rotation) if (!std::isfinite(angle)) return false;
    return o.id < 1000 && std::all_of(o.position.begin(),o.position.end(),[](float v){return std::isfinite(v);}) && std::isfinite(o.draw_distance) && o.draw_distance>=0;
}
bool decode_samp_checkpoint(const SampRpcMessage& rpc, SampCheckpointUpdate& u) {
    if (rpc.id == 37 || rpc.id == 39) return false;
    if (rpc.id == 107 && rpc.payload.size() == 16) { u = {}; u.race=false; for(unsigned i=0;i<3;++i) u.position[i]=get_float(rpc.payload,i*4); u.size=get_float(rpc.payload,12); }
    else if (rpc.id == 38 && rpc.payload.size() == 29) { u = {}; u.race=true; u.type=rpc.payload[0]; for(unsigned i=0;i<3;++i) u.position[i]=get_float(rpc.payload,1+i*4); for(unsigned i=0;i<3;++i) u.next_position[i]=get_float(rpc.payload,13+i*4); u.size=get_float(rpc.payload,25); }
    else return false;
    const auto finite=[](float v){return std::isfinite(v);};
    return std::all_of(u.position.begin(),u.position.end(),finite) &&
           std::all_of(u.next_position.begin(),u.next_position.end(),finite) &&
           std::isfinite(u.size) && u.size>0 && u.size<=1000;
}
bool decode_samp_pickup(const SampRpcMessage& rpc, SampPickupUpdate& u) {
    if (rpc.id != 95 || rpc.payload.size() != 24) return false;
    u.id=static_cast<std::int32_t>(get_u32(rpc.payload,0)); u.model=static_cast<std::int32_t>(get_u32(rpc.payload,4)); u.type=static_cast<std::int32_t>(get_u32(rpc.payload,8)); for(unsigned i=0;i<3;++i) u.position[i]=get_float(rpc.payload,12+i*4);
    return u.id>=0 && u.id<4096 && std::all_of(u.position.begin(),u.position.end(),[](float v){return std::isfinite(v);});
}
bool decode_samp_pickup_destroy(const SampRpcMessage& rpc, std::int32_t& id) { if (rpc.id != 63 || rpc.payload.size()!=4) return false; id=static_cast<std::int32_t>(get_u32(rpc.payload,0)); return id>=0 && id<4096; }
bool decode_samp_map_icon(const SampRpcMessage& rpc, SampMapIconUpdate& u) {
    if (rpc.id != 56 || rpc.payload.size() != 18) return false;
    u.id=rpc.payload[0]; for(unsigned i=0;i<3;++i) u.position[i]=get_float(rpc.payload,1+i*4); u.type=rpc.payload[13]; u.colour=get_u32(rpc.payload,14);
    return std::all_of(u.position.begin(),u.position.end(),[](float v){return std::isfinite(v);}) && u.type < 64;
}
bool decode_samp_map_icon_remove(const SampRpcMessage& rpc, std::uint8_t& id) { if (rpc.id != 57 || rpc.payload.size()!=1) return false; id=rpc.payload[0]; return true; }
bool decode_samp_camera(const SampRpcMessage& rpc, SampCameraUpdate& u) {
    if (rpc.id == 157 && rpc.payload.size()==12) { u={}; for(unsigned i=0;i<3;++i) u.position[i]=get_float(rpc.payload,i*4); return true; }
    if (rpc.id == 158 && rpc.payload.size()==13) { u={}; for(unsigned i=0;i<3;++i) u.target[i]=get_float(rpc.payload,i*4); u.cut=rpc.payload[12]; return true; }
    if (rpc.id == 82 && rpc.payload.size()==33) { u={}; u.position_set=(rpc.payload[0]&1)!=0; for(unsigned i=0;i<3;++i) u.position[i]=get_float(rpc.payload,1+i*4); for(unsigned i=0;i<3;++i) u.target[i]=get_float(rpc.payload,13+i*4); u.time=static_cast<std::int32_t>(get_u32(rpc.payload,25)); u.cut=static_cast<std::uint8_t>(get_u32(rpc.payload,29)); return u.time>=0 && u.time<=600000; }
    return false;
}
bool decode_samp_interior(const SampRpcMessage& rpc, std::uint8_t& interior) { if ((rpc.id!=156 && rpc.id!=118) || rpc.payload.size()!=1) return false; interior=rpc.payload[0]; return true; }
bool decode_samp_virtual_world(const SampRpcMessage& rpc, std::int32_t& world) { if (rpc.id!=48 || rpc.payload.size()!=4) return false; world=static_cast<std::int32_t>(get_u32(rpc.payload,0)); return true; }
bool decode_samp_spectate_vehicle(const SampRpcMessage& rpc, std::uint16_t& vehicle, std::uint8_t& mode) { if (rpc.id!=127 || rpc.payload.size()!=3) return false; vehicle=get_u16(rpc.payload,0); mode=rpc.payload[2]; return mode<=3; }
bool decode_samp_object_move(const SampRpcMessage& rpc, SampObjectUpdate& o) {
    if (rpc.id != 99 || rpc.payload.size() != 42) return false;
    o.id=get_u16(rpc.payload,0); for(unsigned i=0;i<3;++i)o.position[i]=get_float(rpc.payload,2+i*4);
    for(unsigned i=0;i<3;++i)o.target_position[i]=get_float(rpc.payload,14+i*4); o.move_speed=get_float(rpc.payload,26);
    for(unsigned i=0;i<3;++i)o.target_rotation[i]=get_float(rpc.payload,30+i*4); o.moving=true;
    const auto finite=[](float v){return std::isfinite(v);};
    return o.id<1000 && std::isfinite(o.move_speed) && o.move_speed>0 &&
        std::all_of(o.position.begin(),o.position.end(),finite) &&
        std::all_of(o.target_position.begin(),o.target_position.end(),finite) &&
        std::all_of(o.target_rotation.begin(),o.target_rotation.end(),finite);
}
bool decode_samp_object_id(const SampRpcMessage& rpc, std::uint16_t& id) {
    if ((rpc.id!=47 && rpc.id!=122) || rpc.payload.size()!=2) return false; id=get_u16(rpc.payload,0); return id<1000;
}
bool decode_samp_object_transform(const SampRpcMessage& rpc, std::uint16_t& id, std::array<float,3>& value) {
    if ((rpc.id!=45 && rpc.id!=46) || rpc.payload.size()!=14) return false; id=get_u16(rpc.payload,0);
    for(unsigned i=0;i<3;++i)value[i]=get_float(rpc.payload,2+i*4); return id<1000 && std::all_of(value.begin(),value.end(),[](float v){return std::isfinite(v);});
}

bool decode_samp_vehicle_stream(const SampRpcMessage& rpc, SampVehicleStream& vehicle) {
    if (rpc.id != 164 || rpc.payload.size() < 28) return false;
    const auto& body = rpc.payload;
    vehicle.id = get_u16(body, 0);
    vehicle.model = get_u32(body, 2);
    vehicle.position = {get_float(body, 6), get_float(body, 10), get_float(body, 14)};
    vehicle.heading = get_float(body, 18);
    vehicle.colour1 = body[22]; vehicle.colour2 = body[23];
    vehicle.health = get_float(body, 24);
    if (body.size() >= 43) { vehicle.interior=body[28]; vehicle.door_damage=get_u32(body,29); vehicle.panel_damage=get_u32(body,33); vehicle.light_damage=body[37]; vehicle.tyre_damage=body[38]; vehicle.siren=body[39]; }
    return vehicle.id != 0 && vehicle.model >= 400 && vehicle.model <= 611 &&
           std::all_of(vehicle.position.begin(), vehicle.position.end(),
                       [](double x) { return std::isfinite(x); }) &&
           std::isfinite(vehicle.heading) && std::isfinite(vehicle.health);
}

bool decode_samp_vehicle_health(const SampRpcMessage& rpc, std::uint16_t& id, float& health) {
    if (rpc.id != 147 || rpc.payload.size() != 6) return false;
    id = get_u16(rpc.payload, 0);
    health = get_float(rpc.payload, 2);
    return id != 0 && std::isfinite(health);
}
bool decode_samp_player_position(const SampRpcMessage& rpc, SampPlayerStateUpdate& u) {
    if ((rpc.id != 12 && rpc.id != 13) || rpc.payload.size() != 12) return false;
    for (unsigned i=0;i<3;++i) u.position[i] = get_float(rpc.payload, i*4);
    return std::all_of(u.position.begin(), u.position.end(), [](float v){ return std::isfinite(v); });
}
bool decode_samp_player_skin(const SampRpcMessage& rpc, SampPlayerStateUpdate& u) {
    if (rpc.id != 153 || (rpc.payload.size() != 8 && rpc.payload.size() != 10)) return false;
    if (rpc.payload.size() == 8) { u.player_id=static_cast<std::uint16_t>(get_u32(rpc.payload,0)); u.skin=get_u32(rpc.payload,4); u.custom= false; }
    else { u.player_id=get_u16(rpc.payload,0); u.skin=get_u32(rpc.payload,2); u.custom_skin=get_u32(rpc.payload,6); u.custom=true; }
    return u.skin <= 311 || (u.custom && u.custom_skin > 0);
}
bool decode_samp_player_controllable(const SampRpcMessage& rpc, SampPlayerControlUpdate& u) { if (rpc.id != 15 || rpc.payload.size()!=1) return false; u.controllable=rpc.payload[0]!=0; return true; }
bool decode_samp_player_special_action(const SampRpcMessage& rpc, SampPlayerSpecialActionUpdate& u) { if (rpc.id != 88 || rpc.payload.size()!=1 || rpc.payload[0] > 20) return false; u.action=rpc.payload[0]; return true; }
bool decode_samp_player_health(const SampRpcMessage& rpc, float& health) { if (rpc.id != 14 || rpc.payload.size()!=4) return false; health=get_float(rpc.payload,0); return std::isfinite(health) && health>=0 && health<=100; }
bool decode_samp_player_armour(const SampRpcMessage& rpc, float& armour) { if (rpc.id != 66 || rpc.payload.size()!=4) return false; armour=get_float(rpc.payload,0); return std::isfinite(armour) && armour>=0 && armour<=100; }
bool decode_samp_player_attachment(const SampRpcMessage& rpc, SampPlayerAttachmentUpdate& u) {
    if (rpc.id != 113 || (rpc.payload.size()!=7 && rpc.payload.size()!=59)) return false;
    u = {}; u.player_id=get_u16(rpc.payload,0); u.index=get_u32(rpc.payload,2); u.create=(rpc.payload[6] & 1u)!=0;
    if (!u.create) return true;
    u.model=get_u32(rpc.payload,7); u.bone=get_u32(rpc.payload,11);
    for (unsigned i=0;i<3;++i) u.offset[i]=get_float(rpc.payload,15+i*4);
    for (unsigned i=0;i<3;++i) u.rotation[i]=get_float(rpc.payload,27+i*4);
    for (unsigned i=0;i<3;++i) u.scale[i]=get_float(rpc.payload,39+i*4);
    u.colour1=get_u32(rpc.payload,51); u.colour2=get_u32(rpc.payload,55);
    return u.index < 10 && u.model > 0 && u.model < 20000 && u.bone < 128 &&
        std::all_of(u.offset.begin(),u.offset.end(),[](float v){return std::isfinite(v)&&std::abs(v)<100;}) &&
        std::all_of(u.rotation.begin(),u.rotation.end(),[](float v){return std::isfinite(v)&&std::abs(v)<1000;}) &&
        std::all_of(u.scale.begin(),u.scale.end(),[](float v){return std::isfinite(v)&&v>0&&v<100;});
}
bool decode_samp_player_facing(const SampRpcMessage& rpc, float& angle) { if (rpc.id != 19 || rpc.payload.size()!=4) return false; angle=get_float(rpc.payload,0); return std::isfinite(angle); }
bool decode_samp_player_velocity(const SampRpcMessage& rpc, SampPlayerVelocityUpdate& u) { if (rpc.id != 90 || rpc.payload.size()!=12) return false; for (unsigned i=0;i<3;++i) u.velocity[i]=get_float(rpc.payload,i*4); return std::all_of(u.velocity.begin(),u.velocity.end(),[](float v){return std::isfinite(v)&&std::abs(v)<1000;}); }
bool decode_samp_vehicle_position(const SampRpcMessage& rpc, SampVehicleStateUpdate& u) { if (rpc.id!=159 || rpc.payload.size()!=14) return false; u.vehicle_id=get_u16(rpc.payload,0); for(unsigned i=0;i<3;++i)u.position[i]=get_float(rpc.payload,2+i*4); return u.vehicle_id!=0 && std::all_of(u.position.begin(),u.position.end(),[](float v){return std::isfinite(v);}); }
bool decode_samp_vehicle_angle(const SampRpcMessage& rpc, SampVehicleStateUpdate& u) { if (rpc.id!=160 || rpc.payload.size()!=6) return false; u.vehicle_id=get_u16(rpc.payload,0); u.angle=get_float(rpc.payload,2); return u.vehicle_id!=0 && std::isfinite(u.angle); }
bool decode_samp_vehicle_velocity(const SampRpcMessage& rpc, SampVehicleStateUpdate& u) { if (rpc.id!=91 || rpc.payload.size()!=13) return false; u.velocity_type=rpc.payload[0]; for(unsigned i=0;i<3;++i)u.velocity[i]=get_float(rpc.payload,1+i*4); return u.velocity_type<=3 && std::all_of(u.velocity.begin(),u.velocity.end(),[](float v){return std::isfinite(v)&&std::abs(v)<1000;}); }
bool decode_samp_vehicle_damage(const SampRpcMessage& rpc, SampVehicleStateUpdate& u) { if (rpc.id!=106 || rpc.payload.size()!=12) return false; u.vehicle_id=get_u16(rpc.payload,0); u.door_damage=get_u32(rpc.payload,2); u.panel_damage=get_u32(rpc.payload,6); u.light_damage=rpc.payload[10]; u.tyre_damage=rpc.payload[11]; return u.vehicle_id!=0; }

bool decode_samp_chat(const SampRpcMessage& rpc, SampChatMessage& message) {
    if (rpc.id == 101 && rpc.payload.size() >= 3) {
        const auto length = rpc.payload[2];
        if (length > 128 || rpc.payload.size() != 3u + length) return false;
        message.text = std::to_string(get_u16(rpc.payload, 0)) + ": " +
            std::string(rpc.payload.begin() + 3, rpc.payload.end());
        message.colour = 0;
        return true;
    }
    // open.mp SendClientMessage (RPC 93): RGBA uint32, then DynStr32.
    if (rpc.id != 93 || rpc.payload.size() < 8) return false;
    const auto length = get_u32(rpc.payload, 4);
    if (length > 4096 || length != rpc.payload.size() - 8 ||
        (rpc.payload_bits && *rpc.payload_bits != rpc.payload.size() * 8)) return false;
    message.colour = get_u32(rpc.payload, 0);
    message.text.assign(reinterpret_cast<const char*>(rpc.payload.data() + 8), length);
    return true;
}

bool decode_samp_dialog(const SampRpcMessage& rpc, SampDialog& dialog) {
    if (rpc.id != 61 || rpc.payload.size() < 7) return false;
    const auto& b = rpc.payload;
    std::size_t at = 0;
    const auto get16 = [&]() -> std::optional<std::uint16_t> {
        if (at + 2 > b.size()) return std::nullopt;
        const auto value = static_cast<std::uint16_t>(b[at] | (b[at + 1] << 8)); at += 2; return value;
    };
    const auto string8 = [&]() -> std::optional<std::string> {
        if (at >= b.size()) return std::nullopt;
        const auto length = b[at++];
        if (length > b.size() - at) return std::nullopt;
        std::string value(reinterpret_cast<const char*>(b.data() + at), length); at += length; return value;
    };
    const auto id = get16();
    if (!id || at >= b.size()) return false;
    SampDialog candidate;
    candidate.id = static_cast<std::int16_t>(*id);
    candidate.style = b[at++];
    const auto title = string8(); const auto first = string8(); const auto second = string8();
    if (!title || !first || !second || at > b.size()) return false;
    const auto body = decode_samp_compressed_string(b, at, rpc.payload_bits, 4096);
    if (!body) return false;
    candidate.title = *title; candidate.first_button = *first; candidate.second_button = *second;
    candidate.body = *body;
    dialog = std::move(candidate);
    return true;
}

std::vector<std::uint8_t> encode_samp_dialog_response(const SampDialogResponse& response) {
    if ((response.response > 1) || response.text.size() > 255) return {};
    std::vector<std::uint8_t> body{62,
        static_cast<std::uint8_t>(response.id), static_cast<std::uint8_t>(response.id >> 8),
        response.response, static_cast<std::uint8_t>(response.list_item),
        static_cast<std::uint8_t>(response.list_item >> 8),
        static_cast<std::uint8_t>(response.text.size())};
    body.insert(body.end(), response.text.begin(), response.text.end());
    return body;
}

bool decode_samp_text_label(const SampRpcMessage& rpc, SampTextLabel& label) {
    const auto& b = rpc.payload;
    if ((rpc.id != 36 && rpc.id != 58) || b.size() < 2) return false;
    SampTextLabel candidate;
    candidate.wire_id = get_u16(b, 0);
    if (candidate.wire_id >= 2048) return false;
    if (rpc.id == 58) {
        if (b.size() != 2 || (rpc.payload_bits && *rpc.payload_bits != 16)) return false;
        label = std::move(candidate);
        return true;
    }
    if (b.size() < 28) return false;
    candidate.visible = true;
    candidate.colour = get_u32(b, 2);
    for (unsigned i = 0; i < 3; ++i) {
        candidate.position[i] = get_float(b, 6 + i * 4);
        if (!std::isfinite(candidate.position[i])) return false;
    }
    candidate.draw_distance = get_float(b, 18);
    if (!std::isfinite(candidate.draw_distance) || candidate.draw_distance < 0 || b[22] > 1)
        return false;
    candidate.line_of_sight = b[22] != 0;
    candidate.attached_player = get_u16(b, 23);
    candidate.attached_vehicle = get_u16(b, 25);
    const auto text = decode_samp_compressed_string(b, 27, rpc.payload_bits, 1024);
    if (!text) return false;
    candidate.text = *text;
    label = std::move(candidate);
    return true;
}

bool decode_samp_textdraw(const SampRpcMessage& rpc, SampTextDraw& td) {
    if (rpc.id != 134 && rpc.id != 135 && rpc.id != 105) return false;
    const auto& b = rpc.payload;
    auto u16 = [&](std::size_t at) -> std::optional<std::uint16_t> {
        if (at + 2 > b.size()) return std::nullopt;
        return static_cast<std::uint16_t>(b[at] | (b[at + 1] << 8));
    };
    const auto id = u16(0); if (!id) return false;
    constexpr std::uint16_t global_pool = 2048, player_pool = 256;
    if (*id >= global_pool + player_pool) return false;
    td.player = *id >= global_pool; td.id = td.player ? *id - global_pool : *id;
    if (rpc.id == 135) return b.size() == 2 && (!rpc.payload_bits || *rpc.payload_bits == 16);
    std::size_t at = 2;
    auto str16 = [&](std::string& out) {
        const auto n = u16(at); if (!n || *n > 4096 || at + 2 + *n > b.size()) return false;
        at += 2; out.assign(reinterpret_cast<const char*>(b.data() + at), *n); at += *n; return true;
    };
    if (rpc.id == 105) return str16(td.text) && at == b.size();
    if (at >= b.size()) return false;
    const auto flags = b[at++]; td.box = flags & 1; td.alignment = (flags >> 1) & 3; td.proportional = flags & 0x10;
    auto f32 = [&](float& out) { if (at + 4 > b.size()) return false; std::uint32_t bits = b[at] | (b[at+1] << 8) | (b[at+2] << 16) | (b[at+3] << 24); at += 4; std::memcpy(&out, &bits, 4); return std::isfinite(out); };
    auto c32 = [&](std::uint32_t& out) { if (at + 4 > b.size()) return false; out = b[at] | (b[at+1] << 8) | (b[at+2] << 16) | (b[at+3] << 24); at += 4; return true; };
    if (!f32(td.letter_x) || !f32(td.letter_y) || !c32(td.letter_colour) || !f32(td.text_x) || !f32(td.text_y) || !c32(td.box_colour)) return false;
    if (at + 2 > b.size()) return false; td.shadow = b[at++]; td.outline = b[at++];
    if (!c32(td.background_colour) || at + 2 > b.size()) return false;
    td.style = b[at++]; td.selectable = b[at++] != 0;
    if (!f32(td.x) || !f32(td.y) || !u16(at).has_value()) return false; td.model = static_cast<std::int16_t>(*u16(at)); at += 2;
    if (!f32(td.rotation_x) || !f32(td.rotation_y) || !f32(td.rotation_z) || !f32(td.zoom) || !u16(at).has_value()) return false;
    td.colour1 = static_cast<std::int16_t>(*u16(at)); at += 2; if (!u16(at).has_value()) return false; td.colour2 = static_cast<std::int16_t>(*u16(at)); at += 2;
    return str16(td.text) && at == b.size();
}

bool decode_samp_quit(const SampRpcMessage& rpc, std::uint16_t& player_id, std::uint8_t& reason) {
    if (rpc.id != 138 || rpc.payload.size() != 3) return false;
    player_id = get_u16(rpc.payload, 0);
    reason = rpc.payload[2];
    return true;
}

bool SampClientSession::connect(const SampEndpoint& endpoint, const char* nickname,
                                std::uint32_t challenge, std::uint32_t timeout_ms) {
    disconnect();
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    auto payload = encode_samp_login(nickname, challenge);
    if (!connection_.connect(endpoint, timeout_ms)) return false;
    legacy_transport_ = endpoint.transport == SampTransport::legacy;
    if (legacy_transport_) {
        // The server's login serial field encodes a client ID multiplied by 1001.
        static const auto serial = (static_cast<std::uint64_t>(std::random_device{}()) + 1) * 1001;
        char key[17]{};
        std::to_chars(key, key + 16, serial, 16);
        payload = encode_samp_login(nickname, connection_.token() ^ 4057, 4057, "0.3.7", key);
        send_sequence_ = connection_.first_sequence();
    }
    const SampRpcMessage login{25, std::move(payload)};
    codec_ = SampSessionCodec(connection_.negotiated_mtu());
    if (!send_rpc(login)) {
        disconnect_transport();
        return false;
    }
    last_packet_ = std::chrono::steady_clock::now();
    set_play_state(SampPlayState::authenticating);
    return true;
}

void SampClientSession::set_play_state(SampPlayState state) {
    play_state_ = state;
    stage_since_ = std::chrono::steady_clock::now();
}

void SampClientSession::disconnect() noexcept {
    pump_stop_.store(true);
    if(pump_thread_.joinable())pump_thread_.join();
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    pump_enabled_=false;
    queued_events_.clear();delivered_spawn_.reset();
    disconnect_transport();
}

void SampClientSession::disconnect_transport() noexcept {
    if (legacy_transport_ && state() == SampConnectionState::connected) {
        try {
            connection_.send(legacy::encode(send_sequence_, 8, {32}));
        } catch (const std::exception&) {
            // The socket still closes if the best-effort notice cannot be sent.
        }
    }
    connection_.disconnect();
    pending_.clear();
    incoming_.clear();
    receiver_ = {};
    spawn_.reset();
    spawn_info_.reset();
    approved_spawn_.reset();
    assigned_player_id_ = 0;
    send_sequence_ = 0;
    set_play_state(SampPlayState::disconnected);
}

bool SampClientSession::send_rpc(const SampRpcMessage& rpc) {
    if (pending_.size() >= 64) return false;
    const auto sequence = send_sequence_ & (legacy_transport_ ? 0xffff : 0xffffff);
    auto packet = legacy_transport_ ? legacy::encode(sequence, 8, legacy::rpc(rpc.id, rpc.payload))
                                    : codec_.encode_reliable(sequence, rpc);
    if (!connection_.send(packet)) return false;
    ++send_sequence_;
    pending_.push_back({sequence, std::move(packet), 1, std::chrono::steady_clock::now()});
    return true;
}

void SampClientSession::handle_spawn_rpc(const SampRpcMessage& rpc) {
    const auto fail = [this] {
        disconnect_transport();
        set_play_state(SampPlayState::failed);
    };
    if (rpc.id == 139 && play_state_ == SampPlayState::authenticating &&
        rpc.payload.size() >= 15) {
        // open.mp PlayerInit RPC 139 places the little-endian player ID
        // after 104 bits (8 flags, two floats and the 32-bit class count).
        assigned_player_id_ = get_u16(rpc.payload,13);
        if (assigned_player_id_ >= 1000) { fail(); return; }
        if (send_rpc({128, {0, 0}})) set_play_state(SampPlayState::selecting_class);
        else fail();
        return;
    }

    const bool class_reply = rpc.id == 128 && play_state_ == SampPlayState::selecting_class;
    if (class_reply || rpc.id == 68) {
        const std::size_t prefix = class_reply ? 1 : 0;
        const auto size = rpc.payload.size();
        if (size != 46 + prefix && size != 50 + prefix) {
            if (class_reply) fail();
            return;
        }
        if (class_reply && rpc.payload[0] == 0) { fail(); return; }
        SampPlayerSpawn spawn;
        spawn.player_id = assigned_player_id_;
        spawn.team = rpc.payload[prefix];
        spawn.skin = get_u32(rpc.payload, prefix + 1);
        const bool custom = size == 50 + prefix;
        if (custom) spawn.custom_skin = get_u32(rpc.payload, prefix + 5);
        const auto offset = prefix + (custom ? 10 : 6);
        spawn.position = {get_float(rpc.payload, offset), get_float(rpc.payload, offset + 4),
                          get_float(rpc.payload, offset + 8)};
        spawn.yaw = get_float(rpc.payload, offset + 12);
        const auto& p = spawn.position;
        if (!(std::abs(p[0]) < 20000 && std::abs(p[1]) < 20000 &&
              p[2] > -1000 && p[2] < 200000 && std::isfinite(spawn.yaw))) {
            if (class_reply) fail();
            return;
        }
        spawn_info_ = spawn;
        if (class_reply) {
            if (send_rpc({129, {}})) set_play_state(SampPlayState::requesting_spawn);
            else fail();
        }
        return;
    }
    if (rpc.id == 129 && rpc.payload.size() == 4) {
        const auto permission = get_u32(rpc.payload, 0);
        if (play_state_ != SampPlayState::requesting_spawn && permission != 2) return;
        if (!spawn_info_ || (permission != 1 && permission != 2) || !send_rpc({52, {}})) {
            fail();
            return;
        }
        approved_spawn_ = spawn_info_;
        set_play_state(SampPlayState::playing);
    }
}

bool SampClientSession::notify_vehicle(std::uint16_t id, bool entering) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (!legacy_transport_ || state() != SampConnectionState::connected || !id) return false;
    SampRpcMessage rpc{static_cast<std::uint8_t>(entering ? 26 : 154), {}};
    put_u16(rpc.payload, id);
    if (entering) rpc.payload.push_back(0); // Driver seat.
    return send_rpc(rpc);
}

bool SampClientSession::send_vehicle_sync(const SampVehicleSync& sync) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (state() != SampConnectionState::connected) return false;
    const auto body = encode_samp_vehicle_sync(sync);
    const auto packet = legacy_transport_ ? legacy::encode(send_sequence_, 6, body)
                                          : codec_.encode_vehicle_sync(send_sequence_, sync);
    if (body.empty() || packet.empty() || !connection_.send(packet)) return false;
    ++send_sequence_;
    return true;
}

bool SampClientSession::send_passenger_sync(const SampPassengerSync& sync) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (state() != SampConnectionState::connected) return false;
    const auto body = encode_samp_passenger_sync(sync);
    const auto packet = legacy_transport_ ? legacy::encode(send_sequence_, 6, body)
                                          : codec_.encode_passenger_sync(send_sequence_, sync);
    if (body.empty() || packet.empty() || !connection_.send(packet)) return false;
    ++send_sequence_;
    return true;
}

bool SampClientSession::send_foot_sync(const SampFootSync& sync) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (state() != SampConnectionState::connected) return false;
    auto packet = legacy_transport_ ? encode_samp_foot_sync(sync)
                                    : codec_.encode_foot_sync(send_sequence_, sync);
    if (legacy_transport_ && !packet.empty()) packet = legacy::encode(send_sequence_, 6, packet);
    if (packet.empty() || !connection_.send(packet)) return false;
    ++send_sequence_;
    return true;
}

bool SampClientSession::send_chat(const char* message) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (message == nullptr || std::strlen(message) > 128 || state() != SampConnectionState::connected) return false;
    const auto length = std::strlen(message);
    SampRpcMessage rpc{101, {static_cast<std::uint8_t>(length)}};
    rpc.payload.insert(rpc.payload.end(), message, message + length);
    return send_rpc(rpc);
}

bool SampClientSession::send_dialog_response(const SampDialogResponse& response) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    // Real roleplay servers can show authentication or class dialogs before
    // the player spawns. Only an established session may reply.
    if (state() != SampConnectionState::connected ||
        play_state_ == SampPlayState::disconnected || play_state_ == SampPlayState::failed)
        return false;
    auto body = encode_samp_dialog_response(response);
    if (body.empty()) return false;
    body.erase(body.begin());
    return send_rpc({62, std::move(body)});
}

bool SampClientSession::send_textdraw_selection(std::uint16_t id, bool player_textdraw) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (state() != SampConnectionState::connected || play_state_ != SampPlayState::playing ||
        id >= (player_textdraw ? 256 : 2048)) return false;
    const auto wire_id = static_cast<std::uint16_t>(id + (player_textdraw ? 2048 : 0));
    return send_rpc({83, {static_cast<std::uint8_t>(wire_id), static_cast<std::uint8_t>(wire_id >> 8)}});
}
bool SampClientSession::send_pickup_collected(std::int32_t id) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (id < 0 || id >= 4096) return false;
    std::vector<std::uint8_t> body(4);
    const auto value=static_cast<std::uint32_t>(id);
    for (unsigned i=0;i<4;++i) body[i]=static_cast<std::uint8_t>(value>>(8*i));
    return send_rpc({131,std::move(body)});
}

bool SampClientSession::send_model_file_request(std::uint32_t checksum, bool txd) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (state() != SampConnectionState::connected || play_state_ != SampPlayState::playing) return false;
    std::vector<std::uint8_t> body(4); for (unsigned i=0;i<4;++i) body[i]=static_cast<std::uint8_t>(checksum>>(8*i));
    return send_rpc({static_cast<std::uint8_t>(txd ? 182 : 181), std::move(body)});
}
bool SampClientSession::send_model_download_completed() {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (state() != SampConnectionState::connected || play_state_ != SampPlayState::playing) return false;
    return send_rpc({185, {}});
}

std::size_t SampClientSession::retransmit_due(std::uint32_t interval_ms, std::uint8_t max_attempts) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if (interval_ms == 0 || max_attempts == 0) return 0;
    const auto now = std::chrono::steady_clock::now();
    std::size_t resent = 0;
    for (auto& pending : pending_) {
        if (pending.attempts >= max_attempts ||
            now - pending.sent < std::chrono::milliseconds(interval_ms)) continue;
        ++pending.attempts;
        pending.sent = now;
        if (connection_.send(pending.packet)) ++resent;
    }
    pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](const Pending& item) {
        return item.attempts >= max_attempts && now - item.sent >= std::chrono::milliseconds(interval_ms);
    }), pending_.end());
    return resent;
}

SampPacketEvent SampClientSession::read_legacy(std::uint32_t timeout_ms) {
    if (incoming_.empty()) {
        std::vector<std::uint8_t> wire;
        if (!connection_.receive(wire, timeout_ms)) return {};
        const auto datagram = legacy::decode(wire);
        if (!datagram) return {};
        last_packet_ = std::chrono::steady_clock::now();
        for (const auto& range : datagram->acknowledgements) {
            pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](const Pending& item) {
                return item.sequence >= range.first && item.sequence <= range.second;
            }), pending_.end());
        }
        for (const auto& item : datagram->messages) {
            if (receiver_.accept(item, incoming_) && item.reliability >= 8)
                connection_.send(legacy::ack(item.sequence));
        }
    }
    while (!incoming_.empty()) {
        auto item = std::move(incoming_.front());
        incoming_.pop_front();
        SampPacketEvent event;
        event.sequence = item.sequence;
        if (item.body[0] == 20) {
            unsigned payload_bits = 0;
            auto rpc = legacy::read_rpc(item, &payload_bits);
            if (!rpc) continue;
            event.kind = SampPacketKind::rpc;
            event.rpc = {rpc->first, std::move(rpc->second), payload_bits};
            return event;
        }
        if (item.body[0] == samp_vehicle_sync_id) {
            event.vehicle_movement = decode_samp_vehicle_sync(item.body.data(), item.bits);
            if (!event.vehicle_movement) continue;
            event.kind = SampPacketKind::vehicle_sync;
            return event;
        }
        if (item.body[0] == samp_passenger_sync_id) {
            event.passenger_movement = decode_samp_passenger_sync(item.body.data(), item.bits);
            if (!event.passenger_movement) continue;
            event.kind = SampPacketKind::passenger_sync;
            return event;
        }
        if (item.body[0] == samp_foot_sync_id) {
            event.movement = decode_samp_foot_sync(item.body.data(), item.bits);
            if (!event.movement) continue;
            event.kind = SampPacketKind::foot_sync;
            return event;
        }
        if (item.body[0] == 6 && item.body.size() == 5) {
            item.body[0] = 9;
            const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            put_u32(item.body, static_cast<std::uint32_t>(millis));
            connection_.send(legacy::encode(send_sequence_++, 6, item.body));
        }
        if (item.body[0] == 32) {
            disconnect_transport();
            return event;
        }
    }
    return {};
}

SampPacketEvent SampClientSession::poll(std::uint32_t timeout_ms) {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if(!pump_enabled_)return poll_transport(timeout_ms);
    if(queued_events_.empty())return {};
    auto queued=std::move(queued_events_.front());queued_events_.pop_front();
    delivered_spawn_=std::move(queued.spawn);
    return std::move(queued.event);
}

void SampClientSession::start_background_pump() {
    std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
    if(pump_thread_.joinable()||connection_.state()!=SampConnectionState::connected)return;
    pump_stop_.store(false);pump_enabled_=true;
    try {
    pump_thread_=std::thread([this] {
        try {
        const auto movement=[](SampPacketKind kind){return kind==SampPacketKind::foot_sync||kind==SampPacketKind::vehicle_sync||kind==SampPacketKind::passenger_sync;};
        while(!pump_stop_.load()) {
            {
                std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
                if(connection_.state()!=SampConnectionState::connected)break;
                for(unsigned i=0;i<16;++i) {
                    auto event=poll_transport(0);
                    if(event.kind==SampPacketKind::ignored)break;
                    if(event.kind==SampPacketKind::rpc||movement(event.kind)) {
                        if(queued_events_.size()>=1024) {
                            auto drop=std::find_if(queued_events_.begin(),queued_events_.end(),[&](const QueuedEvent& e){return movement(e.event.kind);});
                            if(drop!=queued_events_.end())queued_events_.erase(drop);
                            else if(movement(event.kind))continue;
                            else {disconnect_transport();set_play_state(SampPlayState::failed);break;}
                        }
                        queued_events_.push_back({std::move(event),std::exchange(approved_spawn_,{})});
                    }
                }
                retransmit_due();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
        } catch(...) {
            std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
            disconnect_transport();set_play_state(SampPlayState::failed);
        }
    });
    } catch(...) { pump_enabled_=false; }
}

SampPacketEvent SampClientSession::poll_transport(std::uint32_t timeout_ms) {
    std::vector<std::uint8_t> packet;
    if (state() != SampConnectionState::connected) return {};
    const auto now = std::chrono::steady_clock::now();
    if (now - last_packet_ >= std::chrono::seconds(20) ||
        (play_state_ != SampPlayState::playing && now - stage_since_ >= std::chrono::seconds(10))) {
        disconnect_transport();
        set_play_state(SampPlayState::failed);
        return {};
    }
    SampPacketEvent event;
    if (legacy_transport_) {
        event = read_legacy(timeout_ms);
    } else {
        if (!connection_.receive(packet, timeout_ms)) return {};
        event = codec_.decode(packet);
    }
    if (event.kind != SampPacketKind::ignored && event.kind != SampPacketKind::malformed)
        last_packet_ = std::chrono::steady_clock::now();
    if (event.kind == SampPacketKind::ack) {
        pending_.erase(std::remove_if(pending_.begin(), pending_.end(),
            [sequence = event.sequence](const Pending& item){ return item.sequence == sequence; }), pending_.end());
    }
    if (event.kind == SampPacketKind::rpc) {
        SampPlayerSpawn next;
        if (decode_samp_player_spawn(event.rpc, next)) spawn_ = next;
        if (!legacy_transport_) connection_.send(SampSessionCodec::encode_ack(event.sequence));
        handle_spawn_rpc(event.rpc);
        if (event.model_request) {
            (void)send_model_file_request(event.model_request->dff_checksum, false);
            (void)send_model_file_request(event.model_request->txd_checksum, true);
        }
    }
    return event;
}
} // namespace aura
