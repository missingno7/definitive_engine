#include <definitive/sdl_host.hpp>
#include <definitive/sdl_scene.hpp>
#include <definitive/sdl_picture.hpp>
#include <definitive/sdl_scene_pack.hpp>
#include <definitive/sdl_pack.hpp>
#include <chrono>
#include <fstream>
using namespace def;
int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    {
        sdl::Display d("scene", 80, 60, 8, 6, false, SDL_WINDOW_HIDDEN);
        sdl::SceneRenderer renderer(d.renderer());
        const auto replace_clip = [&](std::uint64_t id, int w, int h,
                                      std::vector<std::shared_ptr<const Image>> frames,
                                      ClipTimeline timeline = {}) {
            const sdl::ClipBinding binding{id, w, h, std::move(frames), timeline};
            return renderer.replace_clips({&binding, 1});
        };
        sdl::Picture picture(d.renderer());
        const std::uint32_t rgb[] = {0x00123456, 0xffabcdef, 1, 2};
        picture.upload_xrgb(2, 2, rgb, Filter::Nearest, false, 1);
        if (picture.get()->format != SDL_PIXELFORMAT_XRGB8888) return 80;
        picture.upload_xrgb(2, 2, rgb, Filter::PixelArt, false, 1);
        if (picture.get()->w <= 2) return 81;
        picture.upload_xrgb(2, 2, rgb, Filter::PixelArt, true, 1);
        if (picture.get()->w != 2) return 82;
        picture.invalidate();
        picture.upload_xrgb(2, 2, rgb, Filter::PixelArt, true, 1);
        if (!picture.get()) return 83;
        const auto props = SDL_GetRendererProperties(d.renderer());
        const auto texture_limit = SDL_GetNumberProperty(props, SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0);
        if (!SDL_SetNumberProperty(props, SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 3)) return 193;
        try {
            picture.upload_xrgb(2, 2, rgb, Filter::PixelArt, false, 2);
            return 194;
        } catch (const std::invalid_argument&) {
        }
        if (!SDL_SetNumberProperty(props, SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, texture_limit) ||
            !picture.get() || picture.get()->w != 2) return 195;
        auto image = [](int w, int h, Color c) {
            return std::make_shared<Image>(w, h, std::vector<Color>(w * h, c));
        };
        // A pack can overlay a sprite that the presenter registered first.
        // Switching generations must recover its earlier art.
        {
            constexpr std::uint64_t key = 300;
            const Color blue{0, 0, 255}, green{0, 255, 0}, red{255, 0, 0};
            renderer.bind(key, {image(2, 2, red), 2, 2, 0, 0});
            renderer.replace(key, image(2, 2, green));
            const SceneSample sample{1, {}, {{{1, 1}, key, {2, 2}, {0, 0}}}};
            std::array<PackLayer, 1> layers;
            layers[0].replacements[key].frames = {image(2, 2, blue)};
            sdl::ScenePack pack(renderer);
            const auto native = [](std::uint64_t) -> Sprite { throw std::runtime_error("sprite already bound"); };
            const auto pixel = [&] {
                renderer.draw(sample, {0, 0, 80, 60}, {8, 6}, Filter::Nearest, true);
                sdl::SurfacePtr result(SDL_RenderReadPixels(d.renderer(), nullptr), SDL_DestroySurface);
                Color color{};
                if (!result || !SDL_ReadSurfacePixel(result.get(), 5, 5, &color.r, &color.g, &color.b, &color.a))
                    throw std::runtime_error(SDL_GetError());
                return color;
            };
            pack.use(nullptr, layers);
            pack.bind(sample, native);
            if (pixel() != blue) return 200;
            renderer.invalidate();
            if (pixel() != blue) return 201;
            pack.use(nullptr, {});
            pack.bind(sample, native);
            if (pixel() != green) return 202;
        }
        renderer.bind(7, {image(2, 2, {255, 0, 0}), 2, 2, 1, 1});
        if (!renderer.replace(7, image(4, 4, {0, 255, 0})) || renderer.replace(7, image(4, 6, {0, 0, 255})))
            return 2;
        SceneSample s{1, {10, 0}, {{{1, 1}, 7, {2, 2}, {12.25, 2}}}};
        // A registered strip with the wrong footprint cannot displace
        // native compositing. Rebinding and removal must take effect at once.
        auto part = s.objects.front();
        if (!renderer.has_part_replacement(part))
            return 41;
        part.asset = 90;
        part.animation = AnimationPhase{91, .5};
        renderer.bind(90, {image(2, 2, {}), 2, 2, 0, 0});
        if (!replace_clip(91, 4, 4, {image(4, 4, {})}) ||
            renderer.has_part_replacement(part) ||
            !replace_clip(91, 2, 2, {image(4, 4, {})}) ||
            !renderer.has_part_replacement(part))
            return 42;
        part.animation->clip = 92;
        if (renderer.has_part_replacement(part)) return 43;
        const sdl::ClipBinding flash{92, 4, 4, {image(4, 4, {})}, {},
                                {{SpriteEffect::Flash, {image(4, 4, {})}}}};
        renderer.bind(90, {image(4, 4, {}), 4, 4, 0, 0});
        part.effect = SpriteEffect::Flash;
        if (!renderer.replace_clips({&flash, 1}) || !renderer.has_part_replacement(part))
            return 44;
        renderer.bind(90, {image(2, 2, {}), 2, 2, 0, 0});
        if (renderer.has_part_replacement(part)) return 45;
        for (bool hd : {false, true, false}) {
            SDL_SetRenderDrawColor(d.renderer(), 0, 0, 0, 255);
            SDL_RenderClear(d.renderer());
            renderer.draw(s, {0, 0, 80, 60}, {20, 10}, Filter::Nearest, hd);
            auto* p = SDL_RenderReadPixels(d.renderer(), nullptr);
            if (!p)
                return 3;
            auto hit = [&](int x, int y) {
                Uint8 r{}, g{}, b{}, a{};
                if (!SDL_ReadSurfacePixel(p, x, y, &r, &g, &b, &a))
                    throw std::runtime_error(SDL_GetError());
                return hd ? g == 255 : r == 255;
            };
            if (!hit(5, 6) || !hit(12, 17) || hit(4, 6) || hit(13, 17) || hit(5, 18))
                return 4;
            SDL_DestroySurface(p);
            renderer.invalidate();
        }
        // A translucent replacement must blend with the previous layer.
        // Allow a one-unit rounding difference between SDL backends.
        if (!renderer.replace(7, image(4, 4, {0, 255, 0, 128})))
            return 46;
        SDL_SetRenderDrawColor(d.renderer(), 255, 0, 0, 255);
        SDL_RenderClear(d.renderer());
        renderer.draw(s, {0, 0, 80, 60}, {20, 10}, Filter::Linear, true);
        auto* blended = SDL_RenderReadPixels(d.renderer(), nullptr);
        Color mixed{};
        bool ok = blended && SDL_ReadSurfacePixel(blended, 6, 7, &mixed.r, &mixed.g, &mixed.b, &mixed.a);
        SDL_DestroySurface(blended);
        if (!ok || std::abs(int(mixed.r) - 127) > 1 || std::abs(int(mixed.g) - 128) > 1 || mixed.b)
            return 47;
        if (!renderer.replace(7, image(4, 4, {0, 255, 0})))
            return 48;
        SDL_SetRenderDrawColor(d.renderer(), 0, 0, 0, 255);
        SDL_Rect outer{6, 0, 40, 60}, restored{};
        if (!SDL_SetRenderClipRect(d.renderer(), &outer) || !SDL_RenderClear(d.renderer()))
            return 12;
        renderer.draw_clipped(s, {0, 0, 80, 60}, {20, 10}, {0, 7, 80, 4}, Filter::Nearest, false);
        auto* pass = SDL_RenderReadPixels(d.renderer(), nullptr);
        if (!pass)
            return 13;
        auto red = [&](int x, int y) {
            Color c{};
            return SDL_ReadSurfacePixel(pass, x, y, &c.r, &c.g, &c.b, &c.a) && c.r == 255;
        };
        const bool clipped = red(6, 7) && !red(5, 7) && !red(6, 6) && !red(6, 11);
        SDL_DestroySurface(pass);
        if (!clipped || !SDL_GetRenderClipRect(d.renderer(), &restored) || !SDL_RectsEqual(&outer, &restored))
            return 14;
        SDL_SetRenderClipRect(d.renderer(), nullptr);
        // A terrain stripe and an adjacent sprite share both edges, including
        // half steps, noninteger output scaling and replacement sprite art.
        sdl::Picture terrain(d.renderer());
        std::vector<Color> stripe(11, {0, 0, 0});
        stripe[4] = stripe[5] = {255, 0, 0};
        terrain.upload(1, 11, stripe, scaler(Filter::Nearest));
        // At a half step the top of a two-texel logical row is outside the clip.
        std::vector<Color> hd_rows(22, {0, 0, 0});
        hd_rows[0] = {255, 0, 0};
        hd_rows[1] = {0, 255, 0};
        sdl::Picture hd_terrain(d.renderer());
        hd_terrain.upload(1, 22, hd_rows, scaler(Filter::Nearest));
        SDL_RenderClear(d.renderer());
        sdl::draw_scrolling_layer(d.renderer(), hd_terrain.get(), {0, 2, 40, 40}, 10, 11, -.5);
        auto* cropped = SDL_RenderReadPixels(d.renderer(), nullptr);
        Color top{};
        if (!cropped || !SDL_ReadSurfacePixel(cropped, 2, 2, &top.r, &top.g, &top.b, &top.a) || top.g != 255)
            return 17;
        SDL_DestroySurface(cropped);
        for (int h : {53, 60})
            for (double offset : {-1.0, -0.75, -0.5, -0.25, 0.0}) {
                SDL_RenderClear(d.renderer());
                sdl::draw_scrolling_layer(d.renderer(), terrain.get(), {0, 0, 40, h}, 10, 11, offset);
                SceneSample joined{1, {}, {{{1, 1}, 7, {2, 2}, {11, 5 + offset}}}};
                renderer.draw(joined, {0, 0, 80, h}, {20, 10}, Filter::Nearest, true);
                auto* frame = SDL_RenderReadPixels(d.renderer(), nullptr);
                if (!frame)
                    return 15;
                bool aligned = true;
                for (int y = 0; y < h; ++y) {
                    Color left{}, right{};
                    aligned &= SDL_ReadSurfacePixel(frame, 39, y, &left.r, &left.g, &left.b, &left.a) &&
                               SDL_ReadSurfacePixel(frame, 40, y, &right.r, &right.g, &right.b, &right.a) &&
                               left.r == right.g;
                }
                SDL_DestroySurface(frame);
                if (!aligned)
                    return 16;
            }
        std::vector<Color> colors{{0, 0, 0, 0}, {17, 0, 0}, {0, 18, 0}};
        auto indexed = [&](int side, std::uint8_t index) {
            std::vector<std::uint8_t> pixels(side * side, index);
            pixels[0] = 0;
            return std::make_shared<Image>(side, side, std::move(pixels), colors);
        };
        renderer.bind(7, {indexed(2, 1), 2, 2, 1, 1});
        if (!renderer.replace(7, indexed(4, 2)))
            return 5;
        std::vector<InspectedPart> draws;
        auto sample = [&](bool hd, std::span<const Color> palette, Color expected) {
            SDL_SetRenderDrawColor(d.renderer(), 0, 0, 0, 255);
            SDL_RenderClear(d.renderer());
            draws.clear();
            renderer.draw(s, {0, 0, 80, 60}, {20, 10}, Filter::Nearest, hd, palette, &draws);
            if (draws.size() != 1 || draws.front().width != 8)
                return false;
            auto* p = SDL_RenderReadPixels(d.renderer(), nullptr);
            if (!p)
                return false;
            Color a{}, b{};
            bool ok = SDL_ReadSurfacePixel(p, 5, 6, &a.r, &a.g, &a.b, &a.a) &&
                      SDL_ReadSurfacePixel(p, 12, 17, &b.r, &b.g, &b.b, &b.a);
            SDL_DestroySurface(p);
            return ok && a == Color{} && b == expected;
        };
        if (!sample(false, {}, colors[1]) || draws[0].source != "original" || draws[0].available != "image" ||
            !sample(true, {}, colors[2]) || draws[0].source != "image" || draws[0].tex_width != 4)
            return 6;
        std::array<Color, 3> live{{{255, 255, 255}, {40, 50, 60}, {70, 80, 90}}};
        if (!sample(true, live, live[2]))
            return 7;
        // Change the same palette in place, keeping the HD texture bound.
        std::swap(live[1], live[2]);
        if (!sample(true, live, live[2]) || !sample(false, live, live[1]) || !sample(false, {}, colors[1]))
            return 8;
        s.objects[0].animation = AnimationPhase{7, .25};
        if (!replace_clip(7, 4, 4, {indexed(4, 1)}) || !sample(true, live, live[2]) ||
            draws[0].source != "image" || draws[0].reason != "Clip has incompatible bounds")
            return 40;
        if (!replace_clip(7, 2, 2, {indexed(4, 2), indexed(4, 1), indexed(4, 2)},
                                   {Playback::Hold, {{.25, .5}}}) ||
            !sample(true, live, live[1]) || draws[0].source != "clip" || draws[0].frame != 1 ||
            draws[0].frames != 3 || !draws[0].reason.empty())
            return 17;
        std::swap(live[1], live[2]);
        if (replace_clip(7, 2, 2, {indexed(4, 2), nullptr}) ||
            replace_clip(7, 2, 2, {indexed(4, 2), indexed(2, 1)}) ||
            replace_clip(7, 2, 2, {}) || !sample(true, live, live[1]))
            return 18;
        s.objects[0].animation->cycles = 2;
        renderer.invalidate();
        if (!sample(true, live, live[2]) || !sample(false, live, live[1]) ||
            !replace_clip(7, 2, 2, {indexed(2, 1)}) || !sample(true, live, live[1]))
            return 19;
        std::array<sdl::ClipBinding, 2> bundle{{{7, 2, 2, {indexed(2, 2)}}, {8, 2, 2, {}}}};
        if (renderer.replace_clips(bundle) || !sample(true, live, live[1]))
            return 21;
        bundle[1].frames = {indexed(2, 1)};
        bundle[1].id = 7;
        if (renderer.replace_clips(bundle) || !sample(true, live, live[1]))
            return 22;
        bundle[1].id = 8;
        if (!renderer.replace_clips(bundle) || !sample(true, live, live[2]))
            return 23;
        s.objects[0].animation->clip = 8;
        if (!sample(true, live, live[1]))
            return 24;
        s.objects[0].animation->clip = 7;
        // An unauthored effect preserves the clip coverage.
        s.objects[0].effect = SpriteEffect::Flash;
        constexpr Color white{255, 255, 255};
        if (!sample(true, live, white) || !sample(false, live, white))
            return 25;
        s.objects[0].effect = SpriteEffect::Black;
        renderer.invalidate();
        if (!sample(true, live, Color{}))
            return 28;
        s.objects[0].effect = SpriteEffect::Flash;
        bundle[0].effects = {{SpriteEffect::Flash, {indexed(4, 1), indexed(4, 2)}}};
        s.objects[0].animation->cycles = .75;
        if (!renderer.replace_clips(bundle) || !sample(true, live, live[2]))
            return 29;
        s.objects[0].animation->cycles = .25;
        if (!sample(true, live, live[1]))
            return 30;
        bundle[0].effects.push_back({SpriteEffect::Flash, {indexed(2, 2)}});
        if (renderer.replace_clips(bundle) || !sample(true, live, live[1]))
            return 31;
        bundle[0].effects.back() = {SpriteEffect::Black, {nullptr}};
        if (renderer.replace_clips(bundle) || !sample(true, live, live[1]))
            return 32;
        bundle[0].effects.clear();
        bundle[0].effects.push_back({EffectKind::Blink, {indexed(2, 1), indexed(2, 2)}});
        s.objects[0].effect = SpriteEffect::Normal;
        s.objects[0].effect_phase = EffectPhase{EffectKind::Blink, 4, 0};
        if (!renderer.replace_clips(bundle) || !sample(true, live, live[1]))
            return 35;
        s.objects[0].effect_phase->progress = 1;
        s.objects[0].effect = SpriteEffect::Black;
        if (!sample(true, live, live[2]) || draws[0].source != "timed clip" || draws[0].frame != 1 ||
            draws[0].applied != SpriteEffect::Normal || draws[0].object.effect != SpriteEffect::Black ||
            !sample(false, live, Color{}) || draws[0].available.find("blink") == std::string::npos)
            return 36;
        s.objects[0].effect_phase.reset();
        s.objects[0].effect = SpriteEffect::Flash;
        bundle[0].effects.clear();
        if (!renderer.replace_clips(bundle) || !sample(true, live, white))
            return 33;
        s.objects[0].animation->clip = 100;
        if (!sample(true, live, white) || !sample(false, live, white))
            return 34;
        s.objects[0].effect = SpriteEffect::Normal;
        if (!sample(true, live, live[2]))
            return 20;
        if (!renderer.replace(7, image(4, 4, {0, 255, 0})))
            return 9;
        renderer.draw(s, {0, 0, 80, 60}, {20, 10}, Filter::Nearest, true, live);
        try {
            renderer.draw_clipped(s, {0, 0, 80, 60}, {20, 10}, {0, 1, 80, 58}, Filter::Nearest, false,
                                  std::span(live).first(1));
            return 10;
        } catch (const std::invalid_argument&) {
        }
        if (SDL_RenderClipEnabled(d.renderer()) || !sample(false, live, live[1]))
            return 11;

        // The beam grows by two links. Its replacement has one transparent
        // middle band. Neither an earlier nor a later classic link may leak.
        constexpr Color blue{0, 0, 255}, green{0, 255, 0}, orange{255, 128, 0};
        renderer.bind(12, {image(1, 1, orange), 1, 1, 0, 0});
        renderer.bind(13, {image(1, 1, green), 1, 1, 0, 0});
        const VisualId root{1, 3};
        auto link = [&](unsigned slot, int x) {
            VisualObject o{{slot, 3}, 12, {1, 1}, {double(x), 2}, {}};
            o.owner = root;
            return o;
        };
        auto head = link(1, 3);
        head.owner.reset();
        head.extent = VisualExtent{42, {2, 1}};
        const SceneSnapshot short_beam(0, {}, {head, link(2, 4)});
        head.position.x = 2;
        head.extent->size.width = 4;
        const VisualObject other{{77, 3}, 13, {1, 1}, {4, 2}, {}};
        const SceneSnapshot long_beam(0, {}, {link(4, 5), other, head, link(2, 3), link(3, 4)});
        auto beam = sample_scene(short_beam, long_beam, .5);
        if (beam.objects[2].extent->size.width != 3 || beam.objects[2].position.x != 2.5 ||
            !renderer.replace_extent(42, std::make_shared<Image>(
                                             3, 1, std::vector<Color>{blue, {0, 0, 0, 0}, blue})) ||
            renderer.replace_extent(42, nullptr))
            return 37;
        auto pixels = [&](const SceneSample& scene, bool hd, std::array<Color, 5> expected) {
            SDL_RenderClear(d.renderer());
            draws.clear();
            renderer.draw(scene, {0, 0, 80, 60}, {8, 6}, Filter::Nearest, hd, {}, &draws);
            auto* p = SDL_RenderReadPixels(d.renderer(), nullptr);
            if (!p)
                return false;
            std::array<Color, 5> actual{};
            int i = 0;
            for (int x : {26, 37, 42, 51, 58}) {
                auto& c = actual[i++];
                if (!SDL_ReadSurfacePixel(p, x, 25, &c.r, &c.g, &c.b, &c.a))
                    throw std::runtime_error(SDL_GetError());
            }
            SDL_DestroySurface(p);
            return expected == actual;
        };
        auto whole = sample_scene(long_beam, long_beam, 1);
        const std::array classic{orange, orange, orange, orange, orange};
        if (!pixels(beam, true, {blue, {}, green, blue, {}}) || draws.size() != 5 ||
            draws[0].source != "suppressed" || draws[1].source != "original" ||
            draws[2].source != "whole" || draws[2].x != 25 || draws[2].width != 30 ||
            draws[3].source != "suppressed" || draws[4].source != "suppressed" ||
            !pixels(whole, false, classic) || draws[2].available != "whole" || draws[2].source != "original")
            return 38;
        whole.objects[2].extent->key = 43;
        if (!pixels(whole, true, classic) || !draws[2].available.empty() ||
            draws[2].reason != "No whole object binding")
            return 39;

        PackCatalog catalog("scene-test");
        PackItem actor;
        actor.name = "actor/body";
        actor.binding = 120;
        actor.width = actor.height = 4;
        actor.frames = {image(4, 4, blue)};
        catalog.add(actor);
        actor.name = "actor/one-shot";
        actor.binding = 121;
        actor.kind = PackKind::animation;
        actor.frames.push_back(image(4, 4, orange));
        catalog.add(actor);
        PackItem tone;
        tone.name = "sound/test";
        tone.binding = 122;
        tone.kind = PackKind::sound;
        tone.sound = {48000, {0, 1}};
        catalog.add(tone);
        tone.name = "music/test";
        tone.binding = 123;
        tone.kind = PackKind::music;
        catalog.add(tone);
        actor.name = "terrain/tile";
        actor.binding = 124;
        actor.kind = PackKind::tile;
        actor.frames.resize(1);
        catalog.add(actor);
        actor.name = "font/glyph";
        actor.binding = 125;
        actor.kind = PackKind::glyph;
        catalog.add(actor);
        actor.name = "terrain/surface";
        actor.binding = 126;
        actor.kind = PackKind::layer;
        actor.frames.clear();
        catalog.add(actor);
        actor.name = "terrain/object";
        actor.binding = 127;
        actor.width = 8;
        catalog.add(actor);
        struct Scratch {
            std::filesystem::path path = "generated-pack-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
            ~Scratch() { std::error_code error; std::filesystem::remove_all(path, error); }
        } scratch;
        export_test_packs(catalog, scratch.path);
        std::filesystem::create_directory(scratch.path / "damaged");
        std::ofstream(scratch.path / "damaged/pack.json") << "{";
        std::vector<PackLayer> found;
        if (sdl::append_optional_pack(found, catalog, scratch.path / "damaged") || !found.empty()) return 190;
        if (!sdl::append_optional_pack(found, catalog, scratch.path / "1x") || found.size() != 1) return 191;
        // A list whose second pack is damaged leaves nothing of the first.
        std::filesystem::create_directory(scratch.path / "listed");
        std::ofstream(scratch.path / "listed/pack-layers.txt") << "layer-1\nlayer-2\n";
        std::filesystem::rename(scratch.path / "damaged", scratch.path / "listed/layer-2");
        std::filesystem::copy(scratch.path / "1x", scratch.path / "listed/layer-1", std::filesystem::copy_options::recursive);
        if (sdl::append_optional_pack(found, catalog, scratch.path / "listed") || found.size() != 1) return 192;
        for (const int density : {1, 2, 4}) {
            std::array layers{load_pack(catalog, scratch.path / (std::to_string(density) + "x"), sdl::read_pack_png)};
            if (layers[0].replacements.size() != catalog.items().size() || layers[0].contains_original_art) return 84;
            const auto& clip = layers[0].replacements.at(121);
            if (clip.frames.size() != 3 || clip.frames.back()->width() != 4 * density || !clip.glow ||
                layers[0].replacements.at(122).sound.pcm.size() != 9600) return 85;

            sdl::SceneRenderer generated(d.renderer());
            sdl::ScenePack pack(generated);
            pack.use(&catalog, layers);
            SceneSample final{1, {}, {{{1, 1}, 120, {4, 4}, {1, 1},
                                       AnimationPhase{121, 1., 0, 0, Playback::Hold}}}};
            pack.bind(final, [](std::uint64_t) -> Sprite { throw std::runtime_error("Missing test actor"); });
            draws.clear();
            generated.draw_clipped(final, {0, 0, 80, 60}, {8, 6}, {0, 0, 40, 50}, Filter::Nearest, true, {}, &draws);
            if (draws.size() != 1 || draws[0].frame != 2 || draws[0].x != 10 || draws[0].y != 10 ||
                !generated.has_part_replacement(final.objects.front())) return 86;
            const auto glowing = pack.glows(final);
            if (glowing.objects.size() != 1) return 196;
            const auto glow_key = glowing.objects.front().asset;
            generated.invalidate();
            if (!generated.contains(glow_key)) return 197;
            final.objects[0].animation->playback = Playback::Loop;
            draws.clear();
            generated.draw(final, {0, 0, 80, 60}, {8, 6}, Filter::Nearest, true, {}, &draws);
            if (draws.size() != 1 || draws[0].frame != 0) return 87;

            TerrainResolver resolver;
            const std::array<std::uint64_t, 4> grid{124, 124, 124, 124};
            const auto terrain_layers = [&] {
                return std::make_shared<const std::vector<PackLayer>>(layers.begin(), layers.end());
            };
            resolver.update(terrain_layers(), grid, 2, 2, 1, 0);
            if (!resolver.at(0, 0).connection || !resolver.at(1, 0).surface) return 88;
            using Cell = PackTerrainStructure::Cell;
            layers[0].terrain = PackTerrain{.cell_size = 4, .from_row = 0, .to_row = 0,
                .structures = {{127, 2, 1, false, {{.tiles = {124}, .match = Cell::named},
                                                {.tiles = {124}, .match = Cell::named}}}},
                .regions = {{.tiles = {124}, .surface = 126}}};
            resolver.update(terrain_layers(), grid, 2, 2, 2, 0);
            if (resolver.at(1, 0).column != 1 || resolver.at(0, 0).surface->binding != 127) return 89;
            layers[0].terrain->structures.clear();
            resolver.update(terrain_layers(), grid, 2, 2, 3, 0);
            if (!resolver.at(0, 0).repeat || resolver.at(0, 0).surface->binding != 126) return 90;
            pack.use(&catalog, {});
            pack.bind(final, [](std::uint64_t) -> Sprite { throw std::runtime_error("Missing test actor"); });
            if (generated.contains(glow_key) || generated.has_part_replacement(final.objects.front()))
                return 198;
            pack.use(&catalog, layers);
            pack.bind(final, [](std::uint64_t) -> Sprite { throw std::runtime_error("Missing test actor"); });
            const auto rebound = pack.glows(final);
            if (rebound.objects.size() != 1 || rebound.objects.front().asset == glow_key) return 199;
        }
    }
    SDL_Quit();
}
