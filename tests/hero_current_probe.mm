// SPDX-License-Identifier: GPL-3.0-only
#include "bsdf_table.hpp"
#include "bsdf_table_fixture.hpp"
#include "render_wire.h"
#include "rgb_spectrum.hpp"
#include "texture_graph_wire.h"
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
namespace {
using namespace rypath;
namespace w = render_wire;
void need(bool ok, const std::string &message) {
    if (!ok)
        throw std::runtime_error(message);
}
std::string utf8(NSString *value) {
    const char *characters = value.UTF8String;
    return characters ? characters : "<nil>";
}
std::string bounded_description(id value) {
    auto text = utf8([value description]);
    constexpr std::size_t limit = 2048;
    if (text.size() > limit) {
        text.resize(limit);
        text += "... [truncated]";
    }
    return text;
}
std::string why(NSError *error) {
    if (!error)
        return "NSError=nil; userInfo=<unavailable>";
    std::ostringstream message;
    std::array<NSError *, 4> visited{nil, nil, nil, nil};
    for (unsigned depth = 0; depth < visited.size(); ++depth) {
        if (depth)
            message << "; underlying[" << depth << "] ";
        visited[depth] = error;
        message << "domain=" << utf8(error.domain) << "; code=" << error.code
                << "; description=" << bounded_description(error.localizedDescription);
        // Match the backend's bounded underlying-error reporting. Compiler
        // details may live in userInfo; report known text keys without dumping
        // arbitrary objects or an unbounded recursive NSError graph.
        message << "; userInfo={";
        bool separator = false;
        for (NSString *key in @[
                 NSLocalizedDescriptionKey, NSLocalizedFailureReasonErrorKey,
                 NSLocalizedRecoverySuggestionErrorKey, NSDebugDescriptionErrorKey
             ]) {
            id value = error.userInfo[key];
            if (!value)
                continue;
            message << (separator ? "; " : "") << utf8(key) << '=' << bounded_description(value);
            separator = true;
        }
        message << "}; userInfoKeys=[";
        unsigned keys = 0;
        for (id key in error.userInfo) {
            if (keys == 16) {
                message << "; ... [truncated]";
                break;
            }
            message << (keys++ ? "; " : "") << bounded_description(key);
        }
        message << ']';
        id value = error.userInfo[NSUnderlyingErrorKey];
        if (![value isKindOfClass:[NSError class]])
            break;
        auto underlying = static_cast<NSError *>(value);
        if (std::find(visited.begin(), visited.end(), underlying) != visited.end()) {
            message << "; underlying=<cycle>";
            break;
        }
        if (depth + 1 == visited.size())
            message << "; underlying=<depth limit>";
        error = underlying;
    }
    return message.str();
}
std::string pipeline_failure(const char *stage, id<MTLDevice> device, NSString *entry,
                             bool families, NSError *error) {
    std::ostringstream message;
    message << "Current hero " << stage << ": entry=" << utf8(entry)
            << "; families=" << (families ? "enabled" : "disabled")
            << "; function_constants={0=true,1..18=" << (families ? "true" : "false")
            << ",20=false,25=true}; device=" << utf8(device.name)
            << "; registry_id=" << device.registryID
            << "; supports_raytracing=" << (device.supportsRaytracing ? "true" : "false");
    if (@available(macOS 14.0, *))
        message << "; gpu_architecture=" << utf8(device.architecture.name);
#if defined(__arm64__)
    message << "; host_architecture=arm64";
#elif defined(__x86_64__)
    message << "; host_architecture=x86_64";
#else
    message << "; host_architecture=other";
#endif
    message << "; os=" << utf8(NSProcessInfo.processInfo.operatingSystemVersionString) << "; "
            << why(error);
    return message.str();
}
id<MTLComputePipelineState> pipeline(id<MTLDevice> device, id<MTLLibrary> library, NSString *name,
                                     bool families) {
    std::cout << "Current hero pipeline begin: entry=" << utf8(name)
              << "; families=" << (families ? "enabled" : "disabled") << std::endl;
    auto values = [MTLFunctionConstantValues new];
    for (unsigned i = 0; i <= 18; ++i) {
        const bool value = i == 0 || families;
        [values setConstantValue:&value type:MTLDataTypeBool atIndex:i];
    }
    const bool yes = true, no = false;
    [values setConstantValue:&no type:MTLDataTypeBool atIndex:20];
    [values setConstantValue:&yes type:MTLDataTypeBool atIndex:25];
    NSError *error = nil;
    auto function = [library newFunctionWithName:name constantValues:values error:&error];
    need(function != nil,
         pipeline_failure("function specialization", device, name, families, error));
    error = nil;
    auto result = [device newComputePipelineStateWithFunction:function error:&error];
    need(result != nil, pipeline_failure("pipeline creation", device, name, families, error));
    std::cout << "Current hero pipeline ready: entry=" << utf8(name)
              << "; families=" << (families ? "enabled" : "disabled") << std::endl;
    return result;
}
template <class T> id<MTLBuffer> upload(id<MTLDevice> device, const std::vector<T> &data) {
    auto b = [device newBufferWithBytes:data.data()
                                 length:data.size() * sizeof(T)
                                options:MTLResourceStorageModeShared];
    need(b != nil, "Current hero fixture buffer");
    return b;
}
void complete_command(id<MTLCommandBuffer> command, const std::string &label) {
    [command commit];
    [command waitUntilCompleted];
    need(command.status == MTLCommandBufferStatusCompleted, label + ": " + why(command.error));
}
void finish(id<MTLCommandBuffer> command, id<MTLBuffer> output, unsigned count,
            const std::string &label, bool preparation = false) {
    complete_command(command, label);
    const auto *result = static_cast<const std::uint32_t *>(output.contents);
    for (unsigned i = 0; i < count; ++i) {
        if (result[i] == 0)
            continue;
        std::string detail;
        if (preparation) {
            constexpr unsigned masks[] = {0, 1, 3, 15, 2, 17};
            constexpr const char *fixtures[] = {"diffuse constant",
                                                "conductor",
                                                "dielectric",
                                                "thin dielectric",
                                                "diffuse transmission",
                                                "coated diffuse",
                                                "coated conductor",
                                                "measured table",
                                                "Fourier table",
                                                "glTF",
                                                "diffuse RGB image",
                                                "coated RGB image",
                                                "coated invalid companion eta",
                                                "coated invalid companion graph"};
            detail = ", material " + std::to_string(i / 6) + " (" + fixtures[i / 6] +
                     "), active mask " + std::to_string(masks[i % 6]) + ", original valid " +
                     std::to_string((result[i] >> 24) & 1) + ", compact valid " +
                     std::to_string((result[i] >> 25) & 1) + ", expected valid " +
                     std::to_string((result[i] >> 26) & 1);
        }
        throw std::runtime_error(label + " mismatch at case " + std::to_string(i) +
                                 ", field mask " + std::to_string(result[i] & 0x00ffffffu) +
                                 detail);
    }
    need(result[count] == 0xa5a5a5a5u, label + " output guard");
    if (preparation) {
        need(output.length == 2 * (count + 1) * sizeof(std::uint32_t),
             label + " completion strip allocation");
        for (unsigned i = 0; i < count; ++i)
            need(result[count + 1 + i] == 0x444f4e31u,
                 label + " missing final comparison at case " + std::to_string(i));
        need(result[2 * count + 1] == 0xa5a5a5a5u, label + " completion strip guard");
    }
}
enum class Mode { all, preparation_only, sampling_only };
int run(const char *path, Mode mode) {
    auto device = MTLCreateSystemDefaultDevice();
#ifdef RYPATH_ALLOW_NO_METAL_DEVICE
    if (!device)
        return 77;
#endif
    need(device != nil, "No Metal device for current hero differential");
    NSError *error = nil;
    auto library =
        [device newLibraryWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:path]]
                            error:&error];
    need(library != nil, "Current hero library: " + why(error));
    const auto directory =
        std::filesystem::temp_directory_path() /
        ("rypath-current-hero-" +
         std::to_string(reinterpret_cast<std::uintptr_t>((__bridge void *)device)));
    std::filesystem::create_directories(directory);
    const auto measured_path = directory / "measured.bsdf",
               fourier_path = directory / "fourier.bsdf";
    table_fixture::write(measured_path, table_fixture::measured());
    table_fixture::write(fourier_path, table_fixture::fourier(3, true, 1, true));
    auto measured_result = read_bsdf_table(measured_path, BsdfTableKind::measured);
    auto fourier_result = read_bsdf_table(fourier_path, BsdfTableKind::fourier);
    std::filesystem::remove_all(directory);
    need(measured_result.table && fourier_result.table, "Current hero real table fixtures");
    auto measured = upload(device, measured_result.table->words),
         fourier = upload(device, fourier_result.table->words);
    const auto rgb_values = srgb_reconstruction_table();
    auto rgb = [device newBufferWithBytes:rgb_values.data()
                                   length:rgb_values.size() * sizeof(float)
                                  options:MTLResourceStorageModeShared];
    auto queue = [device newCommandQueue];
    need(queue && rgb, "Current hero resources");
    if (mode != Mode::preparation_only) {
        for (bool families : {true, false}) {
            // finish() waits and checks every output before temporary command
            // and compiler objects are released ahead of the next pipeline.
            @autoreleasepool {
                const unsigned count = 4224;
                auto state =
                    pipeline(device, library, @"rypath_hero_current_differential", families);
                auto output = [device newBufferWithLength:(count + 1) * 4
                                                  options:MTLResourceStorageModeShared];
                need(output != nil, "Current hero output");
                std::memset(output.contents, 0xa5, output.length);
                auto command = [queue commandBuffer];
                auto encoder = [command computeCommandEncoder];
                need(command && encoder, "Current hero command");
                [encoder setComputePipelineState:state];
                [encoder setBuffer:output offset:0 atIndex:0];
                [encoder setBuffer:measured offset:0 atIndex:1];
                [encoder setBuffer:fourier offset:0 atIndex:2];
                [encoder setBuffer:rgb offset:0 atIndex:3];
                [encoder dispatchThreads:MTLSizeMake(count + 1, 1, 1)
                    threadsPerThreadgroup:MTLSizeMake(1, 1, 1)];
                [encoder endEncoding];
                finish(command, output, count,
                       families ? "Current hero enabled families"
                                : "Current hero disabled families");
                std::cout << "Current hero sampling passed: families="
                          << (families ? "enabled" : "disabled") << "; cases=" << count
                          << std::endl;
            }
        }
    }
    if (mode == Mode::sampling_only) {
        std::cout << "Current hero: 8448 native sampling/evaluation differentials passed"
                  << std::endl;
        return 0;
    }
    // Real preparation fixtures share the original image lookup, graph and
    // scalar material preparation. Last cases invalidate companions only.
    const unsigned kinds[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 11};
    std::vector<w::Material> materials(14);
    std::vector<w::MaterialAuxiliary> auxiliary(14);
    // Zero eta is a valid native alias for eta=1. Use negative finite eta
    // for the companion-only scalar-preparation rejection witness instead.
    std::vector<w::SpectralKnot> knots{{360, 1.5f},
                                       {830, 1.5f},
                                       {360, 2.5f},
                                       {830, 2.5f},
                                       {360, 1.5f},
                                       {420, 1.5f},
                                       {490, -1.f},
                                       {830, -1.f},
                                       {360, .5f},
                                       {420, .5f},
                                       {490, std::numeric_limits<float>::quiet_NaN()},
                                       {830, std::numeric_limits<float>::quiet_NaN()}};
    const auto auxiliary_words = sizeof(w::MaterialAuxiliary) / 4;
    for (unsigned i = 0; i < materials.size(); ++i) {
        auto &m = materials[i];
        auto &a = auxiliary[i];
        m.kind = w::constant_material;
        m.scalar_value = .5f;
        m.scattering = i < 10 ? kinds[i] : i == 10 ? 0 : 5;
        m.eta_begin = 0;
        m.eta_count = 2;
        m.k_begin = 2;
        m.k_count = 2;
        m.optical_extensions = 3;
        m.u_roughness = .2f;
        m.v_roughness = .3f;
        m.remap_roughness = 0;
        m.auxiliary = i * auxiliary_words;
        a.eta_root = a.k_root = a.conductor_reflectance_root = a.transmittance_root =
            a.transmission_scale_root = 0xffffffffu;
        a.interface_eta_root = a.interface_u_roughness_root = a.interface_v_roughness_root =
            0xffffffffu;
        a.thickness_root = a.albedo_root = a.g_root = a.mix_amount_root = 0xffffffffu;
        a.transmittance = .25f;
        a.transmission_scale = 1;
        a.interface_eta_begin = 0;
        a.interface_eta_count = 2;
        a.interface_eta_extend = 1;
        a.interface_u_roughness = .2f;
        a.interface_v_roughness = .3f;
        a.thickness = .1f;
        a.albedo = 0;
        a.g = .125f;
        a.max_depth = 3;
        a.samples = 2;
        for (auto &c : a.gltf.base_color)
            c = .5f;
        a.gltf.metallic = .25f;
        a.gltf.roughness = .5f;
        a.gltf.base_color_texture = a.gltf.metallic_roughness_texture = 0xffffffffu;
    }
    materials[10].kind = materials[11].kind = w::image_material;
    materials[10].image_texture = materials[11].image_texture = 0;
    materials[12].eta_begin = 4;
    materials[12].eta_count = 4;
    materials[13].kind = w::graph_material;
    materials[13].texture_root = 0;
    std::vector<std::uint32_t> data(materials.size() * auxiliary_words);
    auxiliary[7].table_offset = unsigned(data.size());
    data.insert(data.end(), measured_result.table->words.begin(),
                measured_result.table->words.end());
    auxiliary[8].table_offset = unsigned(data.size());
    data.insert(data.end(), fourier_result.table->words.begin(), fourier_result.table->words.end());
    std::memcpy(data.data(), auxiliary.data(), auxiliary.size() * sizeof(auxiliary[0]));
    auto material_buffer = upload(device, materials), data_buffer = upload(device, data),
         knot_buffer = upload(device, knots);
    w::ImageTexture texture{};
    texture.level_count = 1;
    texture.texel_format = w::linear_float_texel_format;
    texture.uscale = texture.vscale = texture.scale = 1;
    texture.filter = w::trilinear_texture_filter;
    texture.max_anisotropy = 8;
    auto textures = upload(device, std::vector{texture});
    auto levels = upload(device, std::vector<w::TextureLevel>{{1, 1, 0}});
    auto texels = upload(device, std::vector<std::uint32_t>{std::bit_cast<std::uint32_t>(.2f),
                                                            std::bit_cast<std::uint32_t>(.5f),
                                                            std::bit_cast<std::uint32_t>(.8f),
                                                            std::bit_cast<std::uint32_t>(1.f)});
    texture_graph_wire::Node node{};
    node.kind = texture_graph_wire::knots;
    node.type = texture_graph_wire::spectrum;
    node.payload[0] = 8;
    node.payload[1] = 4;
    auto nodes = upload(device, std::vector{node});
    w::Parameters parameters{};
    parameters.packet_transport = 2;
    parameters.knot_count = unsigned(knots.size());
    parameters.material_data_words = unsigned(data.size());
    parameters.material_seed = -11;
    w::TextureParameters tp{};
    tp.texture_count = tp.level_count = 1;
    // The FLOAT texel format stores RGBA words even when channels == 3.
    tp.texel_word_count = unsigned(texels.length / sizeof(std::uint32_t));
    tp.spp_scale = 1;
    w::TextureGraphParameters gp{};
    gp.node_count = 1;
    gp.knot_count = unsigned(knots.size());
    const unsigned count = 84;
    constexpr std::size_t guard = 256;
    auto layout = [device newBufferWithLength:5 * sizeof(std::uint32_t)
                                      options:MTLResourceStorageModeShared];
    need(layout != nil, "Current hero preparation layout buffer");
    std::memset(layout.contents, 0xa5, layout.length);
    {
        auto state = pipeline(device, library, @"rypath_hero_current_preparation_layout", true);
        auto command = [queue commandBuffer];
        auto encoder = [command computeCommandEncoder];
        need(command && encoder, "Current hero preparation layout command");
        [encoder setComputePipelineState:state];
        [encoder setBuffer:layout offset:0 atIndex:0];
        [encoder dispatchThreads:MTLSizeMake(2, 1, 1) threadsPerThreadgroup:MTLSizeMake(1, 1, 1)];
        [encoder endEncoding];
        complete_command(command, "Current hero preparation layout");
    }
    const auto *words = static_cast<const std::uint32_t *>(layout.contents);
    const std::size_t stride = words[0], alignment = words[1];
    need(stride > 0 && stride <= 65536 && alignment > 0 && alignment <= guard &&
             (alignment & (alignment - 1)) == 0 && stride % alignment == 0 &&
             guard % alignment == 0 && words[2] == count && words[3] == 1 &&
             words[4] == 0xa5a5a5a5u,
         "Current hero GPU-only preparation layout/guard contract");
    need(stride <= (std::numeric_limits<std::size_t>::max() - 2 * guard) / count,
         "Current hero preparation scratch size overflow");
    auto scratch = [device newBufferWithLength:stride * count + 2 * guard
                                       options:MTLResourceStorageModeShared];
    auto output = [device newBufferWithLength:2 * (count + 1) * sizeof(std::uint32_t)
                                      options:MTLResourceStorageModeShared];
    need(scratch && output, "Current hero preparation scratch/output allocation");
    std::memset(scratch.contents, 0xa5, scratch.length);
    std::memset(output.contents, 0xa5, output.length);
    std::cout << "Current hero preparation opaque GPU record: stride=" << stride
              << "; alignment=" << alignment << "; count=" << count << std::endl;
    const auto guards = [&] {
        const auto *bytes = static_cast<const unsigned char *>(scratch.contents);
        for (std::size_t i = 0; i < guard; ++i)
            need(bytes[i] == 0xa5 && bytes[scratch.length - guard + i] == 0xa5,
                 "Current hero preparation opaque scratch guard");
        const auto *status = static_cast<const std::uint32_t *>(output.contents);
        need(status[count] == 0xa5a5a5a5u && status[2 * count + 1] == 0xa5a5a5a5u,
             "Current hero preparation status/completion guards");
    };
    const std::array<NSString *, 5> entries{
        @"rypath_hero_current_preparation_legacy", @"rypath_hero_current_preparation_compact",
        @"rypath_hero_current_preparation_compare", @"rypath_hero_current_preparation_future",
        @"rypath_hero_current_preparation_compare"};
    for (unsigned pass = 0; pass < entries.size(); ++pass) {
        // Completion separates producer/consumer phases and releases compiler
        // temporaries before the next PSO. All pointer-bearing opaque records
        // and their backing table/RGB buffers remain alive through every pass.
        @autoreleasepool {
            auto state = pipeline(device, library, entries[pass], true);
            auto command = [queue commandBuffer];
            auto encoder = [command computeCommandEncoder];
            need(command && encoder, "Current hero preparation phase command");
            [encoder setComputePipelineState:state];
            [encoder setBuffer:output offset:0 atIndex:0];
            [encoder setBuffer:material_buffer offset:0 atIndex:1];
            [encoder setBuffer:data_buffer offset:0 atIndex:2];
            [encoder setBuffer:knot_buffer offset:0 atIndex:3];
            [encoder setBuffer:rgb offset:0 atIndex:4];
            [encoder setBytes:&parameters length:sizeof(parameters) atIndex:5];
            [encoder setBytes:&tp length:sizeof(tp) atIndex:6];
            [encoder setBuffer:textures offset:0 atIndex:7];
            [encoder setBuffer:levels offset:0 atIndex:8];
            [encoder setBuffer:texels offset:0 atIndex:9];
            [encoder setBuffer:nodes offset:0 atIndex:10];
            [encoder setBytes:&gp length:sizeof(gp) atIndex:11];
            [encoder setBuffer:scratch offset:guard atIndex:12];
            const std::uint32_t after = pass == 4;
            [encoder setBytes:&after length:sizeof(after) atIndex:13];
            // Prepared measured/Fourier records contain pointers into data and
            // RGB. Explicit residency is required when the comparison consumes
            // those pointers through scratch rather than a direct argument.
            for (auto resource :
                 {material_buffer, data_buffer, knot_buffer, rgb, textures, levels, texels, nodes})
                [encoder useResource:resource usage:MTLResourceUsageRead];
            [encoder dispatchThreads:MTLSizeMake(count + 1, 1, 1)
                threadsPerThreadgroup:MTLSizeMake(1, 1, 1)];
            [encoder endEncoding];
            const auto label = "Current hero preparation phase " + std::to_string(pass);
            if (pass == 4)
                finish(command, output, count, label, true);
            else
                complete_command(command, label);
            guards();
        }
    }
    std::cout << "Current hero preparation passed: cases=" << count << std::endl;
    if (mode == Mode::all)
        std::cout
            << "Current hero: 8448 native sampling/evaluation differentials and 84 preparation "
               "fixtures passed\n";
    return 0;
}
} // namespace
int main(int argc, char **argv) {
    @autoreleasepool {
        try {
            constexpr const char *usage =
                "Usage: hero-current-probe [--preparation-only|--sampling-only] LIBRARY";
            need(argc == 2 || argc == 3, usage);
            Mode mode = Mode::all;
            if (argc == 3) {
                const std::string_view option = argv[1];
                need(option == "--preparation-only" || option == "--sampling-only", usage);
                mode =
                    option == "--preparation-only" ? Mode::preparation_only : Mode::sampling_only;
            }
            const char *path = argv[argc - 1];
            need(path[0] != '\0' && !std::string_view(path).starts_with("--"), usage);
            return run(path, mode);
        } catch (const std::exception &e) {
            std::cerr << e.what() << '\n';
            return 1;
        }
    }
}
