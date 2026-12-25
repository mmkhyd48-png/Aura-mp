#include "mesh_preview_gl.hpp"
#include "aura/world.hpp"
#include "aura/gameplay_session.hpp"
#include "aura/control_layout.hpp"

#include <jni.h>
#include <android/log.h>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <utility>

namespace {
std::vector<std::uint8_t> copy_asset(JNIEnv* env, jbyteArray array) {
    constexpr jsize max_size = 64 * 1024 * 1024;
    if (!array) throw std::runtime_error("Missing preview asset");
    const auto size = env->GetArrayLength(array);
    if (size <= 0 || size > max_size) throw std::runtime_error("Invalid preview asset size");
    std::vector<std::uint8_t> bytes(size);
    env->GetByteArrayRegion(array, 0, size, reinterpret_cast<jbyte*>(bytes.data()));
    if (env->ExceptionCheck()) throw std::runtime_error("Could not copy preview asset");
    return bytes;
}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_auramp_preview_MeshPreviewView_draw(
    JNIEnv* env, jclass, jbyteArray dff, jbyteArray txd, jint width, jint height) {
    try {
        const auto mesh_bytes = copy_asset(env, dff);
        const auto texture_bytes = copy_asset(env, txd);
        const auto scene = aura::rw::read_dff_scene({mesh_bytes.data(), mesh_bytes.size()});
        auto preview = aura::make_preview_scene(scene,
            aura::rw::read_txd({texture_bytes.data(), texture_bytes.size()}));
        aura::draw_gl_preview(preview, width, height);
        return nullptr;
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) return nullptr;
        return env->NewStringUTF(error.what());
    }
}

namespace {
std::string asset_path(JNIEnv* env, jstring path) {
    if (!path) throw std::runtime_error("Missing map asset path");
    const auto* chars = env->GetStringUTFChars(path, nullptr);
    if (!chars) throw std::runtime_error("Could not read map asset path");
    const auto release = [&](const char* value) { env->ReleaseStringUTFChars(path, value); };
    const std::unique_ptr<const char, decltype(release)> utf(chars, release);
    return utf.get();
}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_auramp_preview_MeshPreviewView_drawWorld(
    JNIEnv* env, jclass, jstring ide, jstring ipl, jstring img, jint width, jint height) {
    try {
        const auto frame = aura::preview_world_files(asset_path(env, ide),
            asset_path(env, ipl), asset_path(env, img));
        aura::draw_gl_preview(frame, width, height);
        return nullptr;
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) return nullptr;
        return env->NewStringUTF(error.what());
    }
}

namespace {
// Java retains the native lifetime for each call without serializing GL and UI.
// This native lock protects mutable state and permits the SA-MP worker to
// process admission and reliable packets while the GL thread draws a copied
// preview frame, without racing the mutable gameplay session.
struct Session {
    template<class... Args>
    explicit Session(Args&&... args) : game(std::forward<Args>(args)...) { game.enable_background_samp();game.input().retain_unconsumed_motion(true);refresh_hud();refresh_radar(); }
    void refresh_hud() {
        health.store(game.local_health()); armour.store(game.local_armour());
        money.store(game.local_money()); driving.store(game.driving());
        status.store(game.samp_status());
    }
    void refresh_radar() noexcept {
        try {
        const auto now=std::chrono::steady_clock::now();
        if(last_radar.time_since_epoch().count()!=0&&now-last_radar<std::chrono::milliseconds(500))return;
        last_radar=now;
        const auto center=game.minimap_center();
        const auto heading=game.minimap_heading();
        const auto roads=game.minimap_road_segments();
        const auto markers=game.minimap_markers();
        auto wire=std::make_shared<std::vector<jdouble>>(std::initializer_list<jdouble>{
            heading,static_cast<double>(roads.size()),static_cast<double>(markers.size())});
        for(const auto& r:roads)wire->insert(wire->end(),{r[0]-center[0],r[1]-center[1],r[2]-center[0],r[3]-center[1]});
        for(const auto& m:markers)wire->insert(wire->end(),{m.x-center[0],m.y-center[1],static_cast<double>(m.colour),static_cast<double>(m.type)});
        std::atomic_store(&radar_wire,std::shared_ptr<const std::vector<jdouble>>(std::move(wire)));
        } catch(...) { /* Retain the previous valid HUD snapshot. */ }
    }
    void request_resource_install(std::string directory) {
        std::lock_guard<std::mutex> guard(resource_install_mutex);
        resource_install_path=std::move(directory);
        resource_install_pending=true;
    }
    void install_pending_resources() {
        std::string directory;
        {
            std::lock_guard<std::mutex> guard(resource_install_mutex);
            if(!resource_install_pending)return;
            directory=resource_install_path;
            resource_install_pending=false;
        }
        try {game.install_resource_results(directory);}
        catch(const std::exception&){game.diagnostic_event("Android optional resource install failed");}
    }
    // UI writes only an atomic preference. Simulation/render owner applies
    // bounded stream limits; never wait for a large map cache while on UI.
    void request_graphics(int quality) {
        if(quality<0||quality>2)throw std::invalid_argument("Invalid graphics quality");
        pending_graphics.store(quality);
    }
    void apply_pending_graphics() {
        const auto quality=pending_graphics.exchange(-1);
        if(quality<0)return;
        aura::GraphicsSettings settings;
        settings.quality=quality==0?aura::GraphicsQuality::low:quality==2?aura::GraphicsQuality::high:aura::GraphicsQuality::medium;
        game.set_graphics_settings(settings);
    }
    ~Session() {
        stopping.store(true);
        if (worker.joinable()) worker.join();
    }
    void start_simulation_worker() {
        if (worker.joinable()) return;
        stopping.store(false);
        simulated_on_worker.store(true);
        try {
            worker = std::thread([this] {
                auto last=std::chrono::steady_clock::now();
                while (!stopping.load()) {
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        if (stopping.load()) break;
                        const auto now=std::chrono::steady_clock::now();
                        const auto elapsed=std::clamp(std::chrono::duration<double>(now-last).count(),0.0,0.1);
                        last=now;
                        try { apply_pending_graphics(); game.tick(elapsed); }
                        catch (const std::exception&) {
                            try {
                                game.diagnostic_event("Android simulation service failed");
                                game.disconnect_samp();
                            } catch (...) {}
                        }
                        install_pending_resources();
                        refresh_hud();
                        refresh_radar();
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(16));
                }
                simulated_on_worker.store(false);
            });
        } catch(...) {
            simulated_on_worker.store(false);
            throw;
        }
    }
    aura::GameplaySession game;
    std::mutex mutex;
    std::shared_ptr<const std::vector<jdouble>> radar_wire;
    std::chrono::steady_clock::time_point last_radar{};
    std::mutex resource_install_mutex;
    std::string resource_install_path;
    bool resource_install_pending=false;
    std::atomic<bool> stopping{false},driving{false},simulated_on_worker{false};
    std::atomic<int> health{100},armour{0},pending_graphics{-1};
    std::atomic<std::uint32_t> money{0};
    std::atomic<const char*> status{"Disconnected"};
    std::thread worker;
};
struct LockedSession {
    Session& owner;
    std::unique_lock<std::mutex> lock;
    explicit LockedSession(Session& s) : owner(s), lock(s.mutex) {}
    LockedSession(Session& s,std::try_to_lock_t) : owner(s), lock(s.mutex,std::try_to_lock) {}
    explicit operator bool() const noexcept { return lock.owns_lock(); }
    aura::GameplaySession* operator->() { return &owner.game; }
};
Session& raw_session(jlong handle) {
    if (!handle) throw std::runtime_error("Missing gameplay session");
    return *reinterpret_cast<Session*>(static_cast<std::intptr_t>(handle));
}
LockedSession session(jlong handle) { return LockedSession(raw_session(handle)); }
LockedSession try_session(jlong handle) { return LockedSession(raw_session(handle),std::try_to_lock); }
void gameplay_error(JNIEnv* env,const std::exception& error) {
    if(env->ExceptionCheck())return;
    auto cls=env->FindClass("java/lang/IllegalStateException");
    if(cls)env->ThrowNew(cls,error.what());
}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_auramp_preview_GameplayNative_create(
    JNIEnv* env,jclass,jstring ide,jstring ipl,jstring img,jobjectArray cols,
    jdouble x,jdouble y,jdouble z,jint interior,jstring dff,jstring txd,jstring ifp,jstring vehicleDff,jstring vehicleTxd) {
    try {
        if(!cols || interior<0 || interior>255 || env->GetArrayLength(cols)>32)
            throw std::runtime_error("Invalid gameplay inputs");
        std::vector<std::string> paths;
        for(jsize i=0;i<env->GetArrayLength(cols);++i) {
            auto item=static_cast<jstring>(env->GetObjectArrayElement(cols,i));
            paths.push_back(asset_path(env,item));
            env->DeleteLocalRef(item);
        }
        auto result=std::make_unique<Session>(asset_path(env,ide),asset_path(env,ipl),
            asset_path(env,img),paths,std::array<double,3>{x,y,z},static_cast<unsigned>(interior));
        if(bool(dff)!=bool(txd))throw std::runtime_error("Select both character files");
        if(ifp&&!dff)throw std::runtime_error("Animation requires character files");
        if(ifp)result->game.load_animated_dff(asset_path(env,dff),asset_path(env,txd),asset_path(env,ifp));
        else if(dff)result->game.load_character(asset_path(env,dff),asset_path(env,txd));
        if(bool(vehicleDff)!=bool(vehicleTxd))throw std::runtime_error("Select both vehicle files");
        if(vehicleDff)result->game.load_vehicle(1,asset_path(env,vehicleDff),asset_path(env,vehicleTxd));
        return static_cast<jlong>(reinterpret_cast<std::intptr_t>(result.release()));
    } catch(const std::exception& e){gameplay_error(env,e);return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_destroy(
    JNIEnv*,jclass,jlong handle) {
    delete reinterpret_cast<Session*>(static_cast<std::intptr_t>(handle));
}
extern "C" JNIEXPORT jlong JNICALL Java_com_auramp_preview_GameplayNative_createDiscovered(
    JNIEnv* env,jclass,jstring directory,jdouble x,jdouble y,jdouble z,jint interior,jboolean multiplayer) {
    try {
        if (interior < 0 || interior > 255) throw std::runtime_error("Invalid gameplay interior");
        auto result = std::make_unique<Session>(asset_path(env, directory),
            std::array<double,3>{x,y,z}, static_cast<unsigned>(interior), multiplayer == JNI_TRUE);
        // Record only a fixed capability label, never a user path or asset name.
        const bool animated=result->game.diagnostic_log().find("original animated character loaded")!=std::string::npos;
        __android_log_print(ANDROID_LOG_INFO,"AuraGameplay","Original animated character loaded: %s",animated?"yes":"no");
        return static_cast<jlong>(reinterpret_cast<std::intptr_t>(result.release()));
    } catch (const std::exception& e) { gameplay_error(env, e); return 0; }
}
extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_controls(
    JNIEnv* env,jclass,jlong handle,jdouble strafe,jdouble forward,jdouble yaw,jdouble pitch,jboolean jump,jboolean sprint,jboolean crouch,jboolean fire,jboolean aim,jboolean action,jboolean handbrake,jboolean horn) {
    try {
        // MobileInput owns its own short mutex and remains valid for the
        // leased Session lifetime. It does not require the simulation lock.
        auto& input=raw_session(handle).game.input();
        input.movement(strafe,forward);input.look(yaw,pitch);input.jump(jump==JNI_TRUE);input.stance(sprint==JNI_TRUE,crouch==JNI_TRUE);
        input.actions(fire==JNI_TRUE,aim==JNI_TRUE,action==JNI_TRUE,handbrake==JNI_TRUE,horn==JNI_TRUE);
    }catch(const std::exception& e){gameplay_error(env,e);}
}
extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_requestGraphics(
    JNIEnv* env,jclass,jlong handle,jint quality) {
    try { raw_session(handle).request_graphics(quality); }
    catch(const std::exception& e){gameplay_error(env,e);}
}
extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_draw(
    JNIEnv* env,jclass,jlong handle,jdouble elapsed,jint width,jint height) {
    try {
        aura::PreviewScene frame;
        {
            auto game=session(handle);
            if(!game.owner.simulated_on_worker.load()){game.owner.apply_pending_graphics();game->tick(elapsed);game.owner.install_pending_resources();game.owner.refresh_radar();}
            game.owner.refresh_hud();
            frame=game->frame();
        }
        aura::draw_gl_preview(frame,width,height,true);
    }catch(const std::exception& e){gameplay_error(env,e);}
}

extern "C" JNIEXPORT jfloatArray JNICALL Java_com_auramp_preview_GameplayNative_onFootLayout(JNIEnv* env,jclass) {
    const auto layout=aura::default_controls(aura::ControlContext::on_foot);
    jfloat values[24]={};
    for(unsigned i=0;i<layout.count;++i) {
        const auto& s=layout.slots[i];
        int offset=s.action==aura::ControlAction::movement?0:s.action==aura::ControlAction::jump?3:s.action==aura::ControlAction::sprint?6:s.action==aura::ControlAction::crouch?9:s.action==aura::ControlAction::enter_exit?12:s.action==aura::ControlAction::fire?15:s.action==aura::ControlAction::aim?18:s.action==aura::ControlAction::interact?21:-1;
        if(offset>=0){values[offset]=s.x;values[offset+1]=s.y;values[offset+2]=s.radius;}
    }
    auto result=env->NewFloatArray(24);
    if(result)env->SetFloatArrayRegion(result,0,24,values);
    return result;
}

extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_resetContext(JNIEnv*,jclass) { aura::reset_gl_gameplay_context(); }

extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_enterExit(JNIEnv* env,jclass,jlong handle) {
    try {raw_session(handle).game.input().enter_exit();}catch(const std::exception& e){gameplay_error(env,e);}
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_isDriving(JNIEnv* env,jclass,jlong handle) {
    try{return raw_session(handle).driving.load()?JNI_TRUE:JNI_FALSE;}catch(const std::exception& e){gameplay_error(env,e);return JNI_FALSE;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_starterVehicleAvailable(JNIEnv* env,jclass,jlong handle) {
    try{return raw_session(handle).game.starter_vehicle_available()?JNI_TRUE:JNI_FALSE;}catch(const std::exception& e){gameplay_error(env,e);return JNI_FALSE;}
}
extern "C" JNIEXPORT jdoubleArray JNICALL Java_com_auramp_preview_GameplayNative_minimapSnapshot(JNIEnv* env,jclass,jlong handle) {
    try {
        // An immutable snapshot copied by the simulation owner. Even a long
        // map refresh cannot stall an Android touch/HUD event.
        auto wire=std::atomic_load(&raw_session(handle).radar_wire);
        if(!wire)return nullptr;
        auto result=env->NewDoubleArray(static_cast<jsize>(wire->size()));
        if(result)env->SetDoubleArrayRegion(result,0,static_cast<jsize>(wire->size()),wire->data());
        return result;
    } catch(const std::exception& e){gameplay_error(env,e);return nullptr;}
}
extern "C" JNIEXPORT jint JNICALL Java_com_auramp_preview_GameplayNative_localHealth(JNIEnv*,jclass,jlong handle) { try { return raw_session(handle).health.load(); } catch (...) { return 0; } }
extern "C" JNIEXPORT jint JNICALL Java_com_auramp_preview_GameplayNative_localArmour(JNIEnv*,jclass,jlong handle) { try { return raw_session(handle).armour.load(); } catch (...) { return 0; } }
extern "C" JNIEXPORT jlong JNICALL Java_com_auramp_preview_GameplayNative_localMoney(JNIEnv*,jclass,jlong handle) { try { return raw_session(handle).money.load(); } catch (...) { return 0; } }
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_auramp_preview_GameplayNative_drivingLayout(JNIEnv* env,jclass) {
    const auto layout=aura::default_controls(aura::ControlContext::driving);
    jfloat values[24]={};
    for(unsigned i=0;i<layout.count;++i){
        const auto& s=layout.slots[i];
        int offset=s.action==aura::ControlAction::steer?0:s.action==aura::ControlAction::accelerate?6:s.action==aura::ControlAction::brake?9:s.action==aura::ControlAction::enter_exit?12:s.action==aura::ControlAction::handbrake?15:s.action==aura::ControlAction::horn?18:-1;
        if(offset>=0){values[offset]=s.x;values[offset+1]=s.y;values[offset+2]=s.radius;}
    }
    auto result=env->NewFloatArray(24);
    if(result)env->SetFloatArrayRegion(result,0,24,values);
    return result;
}

extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_configureInput(JNIEnv* env,jclass,jlong handle,jdouble deadzone,jdouble sensitivity) {
    try {raw_session(handle).game.input().configure(deadzone,sensitivity);}catch(const std::exception& e){gameplay_error(env,e);}
}

extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_resetControls(
    JNIEnv* env, jclass, jlong handle) {
    try {
        raw_session(handle).game.input().reset();
    } catch (const std::exception& error) {
        gameplay_error(env, error);
    }
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_gameDirectoryReady(
    JNIEnv* env, jclass, jstring path) {
    try {
        aura::discover_game_assets(asset_path(env, path));
        return JNI_TRUE;
    } catch (const std::exception&) { return JNI_FALSE; }
}

extern "C" JNIEXPORT jstring JNICALL Java_com_auramp_preview_GameplayNative_gameDirectoryValidationError(
    JNIEnv* env, jclass, jstring path) {
    try {
        const auto error = aura::validate_game_assets(asset_path(env, path));
        return error.empty() ? nullptr : env->NewStringUTF(error.c_str());
    } catch (const std::exception& e) { gameplay_error(env,e); return nullptr; }
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_startCompanion(
    JNIEnv* env, jclass, jlong handle) {
    try {
        auto locked=session(handle);
        if(!locked->start_mta_companion())return JNI_FALSE;
        locked.owner.start_simulation_worker();return JNI_TRUE;
    }
    catch (const std::exception& e) { gameplay_error(env,e); return JNI_FALSE; }
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_applyCompanion(
    JNIEnv* env, jclass, jlong handle, jint sequence, jint localId, jdoubleArray actors) {
    try {
        if (!actors) return JNI_FALSE;
        const auto count = env->GetArrayLength(actors);
        if (count < 6 || count > 96 || count % 6 != 0) return JNI_FALSE;
        std::array<double,96> rows{};
        env->GetDoubleArrayRegion(actors,0,count,rows.data());
        if (env->ExceptionCheck()) return JNI_FALSE;
        const auto snapshot = aura::decode_mta_companion_snapshot(sequence,localId,rows.data(),static_cast<std::size_t>(count));
        return snapshot && session(handle)->apply_mta_companion(*snapshot) ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& e) { gameplay_error(env,e); return JNI_FALSE; }
}
// MethodChannel exchanges run on Android UI. The render/simulation owner
// may be decoding many original assets. A busy frame is not a rejected
// snapshot and must never block the UI or make the companion close.
extern "C" JNIEXPORT jdoubleArray JNICALL Java_com_auramp_preview_GameplayNative_nativeExchangeCompanion(
    JNIEnv* env,jclass,jlong handle,jint sequence,jint localId,jdoubleArray actors) {
    try {
        std::optional<aura::MtaCompanionSnapshot> snapshot;
        if(actors){
            const auto count=env->GetArrayLength(actors);
            if(count<6||count>96||count%6!=0)throw std::invalid_argument("Invalid companion roster");
            std::array<double,96> rows{};
            env->GetDoubleArrayRegion(actors,0,count,rows.data());
            if(env->ExceptionCheck())return nullptr;
            snapshot=aura::decode_mta_companion_snapshot(sequence,localId,rows.data(),static_cast<std::size_t>(count));
            if(!snapshot)throw std::invalid_argument("Invalid companion snapshot");
        }else if(sequence!=-1||localId!=0)throw std::invalid_argument("Invalid empty companion exchange");
        auto locked=try_session(handle);
        if(!locked)return nullptr; // transient busy; Java sends ready=false
        if(snapshot&&!locked->apply_mta_companion(*snapshot))throw std::invalid_argument("Companion snapshot rejected");
        const auto direction=locked->mta_companion_direction();
        auto result=env->NewDoubleArray(2);
        if(result)env->SetDoubleArrayRegion(result,0,2,direction.data());
        return result;
    }catch(const std::exception& e){gameplay_error(env,e);return nullptr;}
}
extern "C" JNIEXPORT jdoubleArray JNICALL Java_com_auramp_preview_GameplayNative_companionDirection(
    JNIEnv* env, jclass, jlong handle) {
    try {
        auto direction = session(handle)->mta_companion_direction();
        auto result = env->NewDoubleArray(2);
        if (result) env->SetDoubleArrayRegion(result,0,2,direction.data());
        return result;
    } catch (const std::exception& e) { gameplay_error(env,e); return nullptr; }
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_connectSamp(
    JNIEnv* env, jclass, jlong handle, jstring host, jint port, jstring nickname,
    jlong challenge, jint timeout) {
    try {
        if (port <= 0 || port > 65535 || timeout <= 0) throw std::runtime_error("Invalid SA-MP endpoint");
        auto locked=session(handle);
        if (!locked->start_samp({asset_path(env, host), static_cast<std::uint16_t>(port)},
            asset_path(env, nickname), static_cast<std::uint32_t>(challenge))) return JNI_FALSE;
        locked.owner.refresh_hud();
        locked.owner.start_simulation_worker();
        return JNI_TRUE;
    } catch (const std::exception& e) { gameplay_error(env, e); return JNI_FALSE; }
}

extern "C" JNIEXPORT jstring JNICALL Java_com_auramp_preview_GameplayNative_nativeSampStatus(
    JNIEnv* env, jclass, jlong handle) {
    try { return env->NewStringUTF(raw_session(handle).status.load()); }
    catch (const std::exception& e) { gameplay_error(env, e); return nullptr; }
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_nativeSendSampChat(
    JNIEnv* env, jclass, jlong handle, jbyteArray message) {
    try {
        if (!message) return JNI_FALSE;
        const auto length = env->GetArrayLength(message);
        if (length <= 0 || length > 128) return JNI_FALSE;
        std::string text(length, '\0');
        env->GetByteArrayRegion(message, 0, length, reinterpret_cast<jbyte*>(text.data()));
        if (env->ExceptionCheck() || text.find('\0') != std::string::npos) return JNI_FALSE;
        return session(handle)->send_samp_chat(text.c_str()) ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& e) { gameplay_error(env, e); return JNI_FALSE; }
}

extern "C" JNIEXPORT jbyteArray JNICALL Java_com_auramp_preview_GameplayNative_nativeTakeSampChat(
    JNIEnv* env, jclass, jlong handle) {
    try {
        auto locked=try_session(handle);if(!locked)return nullptr;
        const auto text=locked->take_samp_chat();locked.lock.unlock();
        if (text.empty()) return nullptr;
        auto result = env->NewByteArray(static_cast<jsize>(text.size()));
        if (result) env->SetByteArrayRegion(result, 0, static_cast<jsize>(text.size()),
                                           reinterpret_cast<const jbyte*>(text.data()));
        return result;
    } catch (const std::exception& e) { gameplay_error(env, e); return nullptr; }
}

extern "C" JNIEXPORT jbyteArray JNICALL Java_com_auramp_preview_GameplayNative_nativeTakeSampDialog(
    JNIEnv* env, jclass, jlong handle) {
    try {
        auto locked=try_session(handle);if(!locked)return nullptr;
        const auto dialog=locked->take_samp_dialog();locked.lock.unlock();
        if (!dialog) return nullptr;
        std::string wire;
        wire.append(reinterpret_cast<const char*>(&dialog->id), sizeof(dialog->id));
        wire.push_back(static_cast<char>(dialog->style));
        for (const auto* field : {&dialog->title, &dialog->first_button, &dialog->second_button, &dialog->body}) {
            if (field->size() > 4096 || field->find('\0') != std::string::npos) return nullptr;
            const std::uint16_t length = static_cast<std::uint16_t>(field->size());
            wire.push_back(static_cast<char>(length)); wire.push_back(static_cast<char>(length >> 8));
            wire.append(*field);
        }
        auto result = env->NewByteArray(static_cast<jsize>(wire.size()));
        if (result) env->SetByteArrayRegion(result, 0, static_cast<jsize>(wire.size()), reinterpret_cast<const jbyte*>(wire.data()));
        return result;
    } catch (const std::exception& e) { gameplay_error(env, e); return nullptr; }
}

extern "C" JNIEXPORT jbyteArray JNICALL Java_com_auramp_preview_GameplayNative_nativeTakeSampTextDraw(
    JNIEnv* env, jclass, jlong handle) {
    try {
        auto locked=try_session(handle);if(!locked)return nullptr;
        const auto td=locked->take_samp_textdraw();locked.lock.unlock();if(!td)return nullptr;
        std::string wire;
        auto put16 = [&](std::uint16_t v) { wire.push_back(static_cast<char>(v)); wire.push_back(static_cast<char>(v >> 8)); };
        auto putf = [&](float v) { std::uint32_t bits; std::memcpy(&bits, &v, 4); for (unsigned i=0;i<4;++i) wire.push_back(static_cast<char>(bits >> (8*i))); };
        put16(td->id); wire.push_back(td->player); wire.push_back(td->selectable); putf(td->x); putf(td->y);
        putf(td->letter_x); putf(td->letter_y); wire.append(reinterpret_cast<const char*>(&td->letter_colour), 4);
        put16(static_cast<std::uint16_t>(std::min<std::size_t>(td->text.size(), 4096))); wire.append(td->text.data(), std::min<std::size_t>(td->text.size(), 4096));
        auto result = env->NewByteArray(static_cast<jsize>(wire.size()));
        if (result) env->SetByteArrayRegion(result, 0, static_cast<jsize>(wire.size()), reinterpret_cast<const jbyte*>(wire.data()));
        return result;
    } catch (...) { return nullptr; }
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_selectSampTextDraw(JNIEnv*, jclass, jlong handle, jint id, jboolean player) {
    try { return id >= 0 && id < (player == JNI_TRUE ? 256 : 2048) && session(handle)->select_samp_textdraw(static_cast<std::uint16_t>(id), player == JNI_TRUE) ? JNI_TRUE : JNI_FALSE; }
    catch (...) { return JNI_FALSE; }
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_nativeSendSampDialogResponse(
    JNIEnv* env, jclass, jlong handle, jint id, jint response, jint listItem, jbyteArray text) {
    try {
        if (!text || response < 0 || response > 1 || listItem < -1 || listItem > 32767) return JNI_FALSE;
        const auto length = env->GetArrayLength(text); if (length > 255) return JNI_FALSE;
        std::string value(length, '\0'); env->GetByteArrayRegion(text, 0, length, reinterpret_cast<jbyte*>(value.data()));
        if (value.find('\0') != std::string::npos) return JNI_FALSE;
        return session(handle)->send_samp_dialog_response({static_cast<std::int16_t>(id), static_cast<std::uint8_t>(response), static_cast<std::int16_t>(listItem), std::move(value)}) ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& e) { gameplay_error(env, e); return JNI_FALSE; }
}

extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_disconnectSamp(
    JNIEnv* env, jclass, jlong handle) {
    try { auto locked=session(handle);locked->disconnect_samp();locked.owner.refresh_hud(); } catch (const std::exception& e) { gameplay_error(env, e); }
}
extern "C" JNIEXPORT void JNICALL Java_com_auramp_preview_GameplayNative_requestResourceInstall(
    JNIEnv* env, jclass, jlong handle, jstring cacheDirectory) {
    try {
        // The Flutter/Android UI periodically requests this. Copy only a short
        // path here; verified assets are decoded by the simulation/render
        // owner and never while blocking the input/UI event thread.
        raw_session(handle).request_resource_install(asset_path(env,cacheDirectory));
    }
    catch (const std::exception& e) { gameplay_error(env, e); }
}

extern "C" JNIEXPORT jint JNICALL Java_com_auramp_preview_GameplayNative_radioRate(JNIEnv*, jclass, jlong handle) {
    try { return session(handle)->radio_rate(); } catch (...) { return 0; }
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_loadAudio(JNIEnv* env, jclass, jlong handle, jstring directory) {
    try { return session(handle)->load_audio(asset_path(env, directory)) ? JNI_TRUE : JNI_FALSE; } catch (...) { return JNI_FALSE; }
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_auramp_preview_GameplayNative_openRadioTrack(JNIEnv*, jclass, jlong handle, jint track) {
    try { return track >= 0 && session(handle)->open_radio_track(static_cast<std::size_t>(track)) ? JNI_TRUE : JNI_FALSE; }
    catch (...) { return JNI_FALSE; }
}
extern "C" JNIEXPORT jint JNICALL Java_com_auramp_preview_GameplayNative_radioChannels(JNIEnv*, jclass, jlong handle) {
    try { return session(handle)->radio_channels(); } catch (...) { return 0; }
}
extern "C" JNIEXPORT jshortArray JNICALL Java_com_auramp_preview_GameplayNative_readRadioFrames(JNIEnv* env, jclass, jlong handle, jint frames) {
    try {
        if (frames <= 0 || frames > 4096) return nullptr;
        auto locked=session(handle);
        const auto channels = locked->radio_channels(); if (channels <= 0 || channels > 2) return nullptr;
        std::vector<std::int16_t> pcm(static_cast<std::size_t>(frames) * channels);
        const auto got = locked->read_radio_frames(pcm.data(), frames);
        auto result = env->NewShortArray(static_cast<jsize>(got * channels));
        if (result) env->SetShortArrayRegion(result, 0, static_cast<jsize>(got * channels), reinterpret_cast<const jshort*>(pcm.data()));
        return result;
    } catch (...) { return nullptr; }
}
extern "C" JNIEXPORT jshortArray JNICALL Java_com_auramp_preview_GameplayNative_readMixedFrames(JNIEnv* env, jclass, jlong handle, jint frames) {
    try {
        if (frames <= 0 || frames > 4096) return nullptr;
        std::vector<std::int16_t> pcm(static_cast<std::size_t>(frames));
        // A render preparation may hold the session mutex. Supply silence
        // instead of stalling the playback thread behind a heavy frame.
        auto locked=try_session(handle);
        const auto got=locked?locked->read_mixed_frames(pcm.data(),frames):static_cast<std::size_t>(frames);
        if(locked)locked.lock.unlock();
        auto result = env->NewShortArray(static_cast<jsize>(got));
        if (result) env->SetShortArrayRegion(result, 0, static_cast<jsize>(got), reinterpret_cast<const jshort*>(pcm.data()));
        return result;
    } catch (...) { return nullptr; }
}
