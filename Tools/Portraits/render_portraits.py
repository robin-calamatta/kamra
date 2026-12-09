"""KAMRA - head-and-shoulders photographs of the hotel's own MetaHumans, for the painted portraits on its walls.

One at a time: spawn the MetaHuman in an empty level, light it the way an old portrait painter would (one warm key
high on one side, a faint fill, black behind), frame the head with a long lens, wait (ticking) until its materials,
textures and hair have compiled and streamed, capture, export a PNG to SourceAssets/Generated/Portraits/raw/, and
throw the actor away before the next one (16 GB machine). make_portraits.py then paints over them and
import_portraits.py brings them in.

The capture needs a ticking editor (shaders and grooms finish on the game thread), so this runs in the full editor,
offscreen, and quits when done:
  UnrealEditor.exe "<project>" -ExecutePythonScript="<project>/Tools/Portraits/render_portraits.py" -RenderOffscreen -unattended -nosplash -NoTextureStreaming
"""
import os
import unreal

BUILT = "/Game/Kamra/Characters/MetaHumans/Built"
SITTERS = ["Arthur", "Attendant", "BathGhost", "Bellman", "Charlotte", "Daniel", "Drowned", "Evelyn", "Groundskeeper",
           "Harrow", "HollowGuestA", "HollowGuestB", "Shear", "Waitress"]
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
OUT = os.path.join(PROJECT, "SourceAssets", "Generated", "Portraits", "raw")
W, H = 768, 1024
DISTANCE = 140.0      # cm, with a 17 degree lens: about 42 x 56 cm of sitter
AIM_BELOW_HEAD = 4.0  # the eyes land about 29% down the frame (KamraNightmareFX's painted portraits expect that)
SETTLE_SECONDS = 25.0 # ticking time for shaders, textures and grooms before the shot
MAX_WAIT = 240.0      # give up waiting for compiles after this and take it anyway


def log(msg):
    unreal.log_warning(f"KAMRA_PORTRAIT: {msg}")


class Studio:
    def __init__(self):
        os.makedirs(OUT, exist_ok=True)
        self.les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        self.eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        # a fresh name each run: /Temp can still hold the last run's studio
        import time
        if not self.les.new_level(f"/Temp/KamraPortraitStudio_{int(time.time())}"):
            log("new_level failed; using a blank map")
            unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        self.world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        self.rt = unreal.RenderingLibrary.create_render_target2d(self.world, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8)
        self.capture_actor = self.eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0))
        cap = self.capture_actor.capture_component2d
        cap.set_editor_property("texture_target", self.rt)
        cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        cap.set_editor_property("fov_angle", 17.0)
        cap.set_editor_property("capture_every_frame", True)  # keeps its history warm while we wait
        pp = cap.get_editor_property("post_process_settings")
        for prop, val in (("auto_exposure_min_brightness", 1.0), ("auto_exposure_max_brightness", 1.0), ("auto_exposure_bias", 0.0),
                          ("vignette_intensity", 0.0), ("film_grain_intensity", 0.0), ("motion_blur_amount", 0.0)):
            pp.set_editor_property(f"override_{prop}", True)
            pp.set_editor_property(prop, val)
        cap.set_editor_property("post_process_settings", pp)
        self.cap = cap
        self.queue = list(SITTERS)
        self.actor = None
        self.lights = []
        self.name = None
        self.waited = 0.0
        self.stage = "next"   # next -> load (meshes loaded, wait) -> spawn -> shoot
        self.pause = 3.0
        self.handle = unreal.register_slate_post_tick_callback(self.tick)

    def blueprint(self, name):
        bp_path = f"{BUILT}/MH_{name}/BP_MH_{name}"
        if not unreal.EditorAssetLibrary.does_asset_exist(bp_path):
            found = [a for a in unreal.EditorAssetLibrary.list_assets(f"{BUILT}/MH_{name}", recursive=False) if "/BP_" in a]
            if not found:
                return None
            bp_path = found[0].split(".")[0]
        return unreal.EditorAssetLibrary.load_blueprint_class(bp_path)

    def head(self):
        for comp in self.actor.get_components_by_class(unreal.SkeletalMeshComponent):
            if comp.does_socket_exist("head"):
                return comp
        return None

    def setup(self, name):
        cls = self.blueprint(name)
        if not cls:
            log(f"{name}: no blueprint, skipped")
            return False
        self.actor = self.eas.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        self.full_detail(name)
        comp = self.head()
        if not comp:
            log(f"{name}: no head socket, skipped")
            self.teardown()
            return False
        head = comp.get_socket_location("head")
        face_dir = comp.get_right_vector()  # MetaHuman meshes face their component +Y
        face_dir = unreal.Vector(face_dir.x, face_dir.y, 0).normal()
        side = unreal.Vector(-face_dir.y, face_dir.x, 0)
        aim = head - unreal.Vector(0, 0, AIM_BELOW_HEAD)
        eye = aim + face_dir * DISTANCE + unreal.Vector(0, 0, 3.0)
        self.capture_actor.set_actor_location(eye, False, False)
        self.capture_actor.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(eye, aim), False)
        key = self.eas.spawn_actor_from_class(unreal.SpotLight, aim + face_dir * 110.0 + side * 90.0 + unreal.Vector(0, 0, 90.0))
        key.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(key.get_actor_location(), aim), False)
        kc = key.spot_light_component
        kc.set_intensity(420.0)
        kc.set_light_color(unreal.LinearColor(1.0, 0.8, 0.58, 1.0))
        kc.set_editor_property("outer_cone_angle", 32.0)
        kc.set_editor_property("source_radius", 30.0)
        fill = self.eas.spawn_actor_from_class(unreal.PointLight, aim + face_dir * 130.0 - side * 130.0)
        fill.point_light_component.set_intensity(30.0)
        fill.point_light_component.set_light_color(unreal.LinearColor(0.5, 0.56, 0.72, 1.0))
        fill.point_light_component.set_cast_shadows(False)
        self.lights = [key, fill]
        return True

    def full_detail(self, name):
        # MetaHuman LOD sync picks the level of detail from the viewport; with only a scene capture it drops to the
        # lowest LODs, where hair and eyebrows are switched off. Pin everything to LOD 0.
        grooms = 0
        for c in self.actor.get_components_by_class(unreal.ActorComponent):
            cls = c.get_class().get_name()
            if "LODSync" in cls:
                for prop, val in (("forced_lod", 0), ("num_lods_to_sync", -1)):
                    try:
                        c.set_editor_property(prop, val)
                    except Exception:
                        pass
                c.set_component_tick_enabled(False)
            elif "Groom" in cls:
                grooms += 1
                for fn in ("set_forced_lod",):
                    try:
                        getattr(c, fn)(0)
                    except Exception:
                        pass
                try:
                    c.set_editor_property("lod_bias", 0)
                except Exception:
                    pass
                c.set_visibility(True, False)
            elif isinstance(c, unreal.SkinnedMeshComponent):
                try:
                    c.set_forced_lod(1)  # 1 = LOD 0 (0 means automatic)
                except Exception:
                    pass
        log(f"{name}: {grooms} groom components pinned to LOD 0")

    def teardown(self):
        for l in self.lights:
            self.eas.destroy_actor(l)
        self.lights = []
        if self.actor:
            self.eas.destroy_actor(self.actor)
        self.actor = None
        self.stage = "next"
        self.pause = 3.0  # let the level settle before loading the next sitter (no forced GC: it races async loads)

    def compiling(self):
        try:
            return unreal.ShaderCompilingManager.get_num_remaining_jobs() > 0  # not exposed in every build
        except Exception:
            return False

    def preload(self, name):
        # Every mesh, groom and blueprint of this sitter, loaded completely before anything is spawned.
        count = 0
        for path in unreal.EditorAssetLibrary.list_assets(f"{BUILT}/MH_{name}", recursive=True):
            if unreal.EditorAssetLibrary.load_asset(path.split(".")[0]):
                count += 1
        return count

    def tick(self, dt):
        try:
            if self.pause > 0.0:
                self.pause -= dt
                return
            if self.stage == "next":
                if not self.queue:
                    unreal.unregister_slate_post_tick_callback(self.handle)
                    log("done")
                    unreal.SystemLibrary.quit_editor()
                    return
                self.name = self.queue.pop(0)
                log(f"{self.name}: loaded {self.preload(self.name)} assets")
                self.stage = "spawn"
                self.pause = 5.0
                return
            if self.stage == "spawn":
                self.waited = 0.0
                if self.setup(self.name):
                    self.stage = "shoot"
                else:
                    self.stage = "next"
                return
            self.waited += dt
            if self.waited < SETTLE_SECONDS or (self.compiling() and self.waited < MAX_WAIT):
                return
            self.cap.capture_scene()
            unreal.RenderingLibrary.export_render_target(self.world, self.rt, OUT, f"{self.name}.png")
            log(f"{self.name}: captured after {self.waited:.0f}s")
            self.teardown()
        except Exception as e:
            log(f"{self.name}: failed: {e}")
            self.teardown()


STUDIO = Studio()
