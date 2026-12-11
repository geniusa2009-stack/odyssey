// Profile the shipped mobile GLBs on an Apple GPU. This measures just the spacecraft pass.
// swiftc -O profile_metal.swift -o /tmp/odyssey-metal
// /tmp/odyssey-metal /path/to/ArtSource/ExplorerFamily
import Foundation
import MetalKit
import simd

typealias V3 = SIMD3<Float>
typealias V4 = SIMD4<Float>
typealias Record = [String: Any]
let width = 854, height = 480, sampleCount = 64, warmup = 20, rounds = 4
let art = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
guard let device = MTLCreateSystemDefaultDevice(), let queue = device.makeCommandQueue() else {
    fatalError("A Metal device is required.")
}

let shader = """
#include <metal_stdlib>
using namespace metal;
struct Out { float4 clip [[position]]; float3 n; float2 uv; };
vertex Out meshVertex(uint i [[vertex_id]], device const packed_float3* p [[buffer(0)]],
    device const packed_float3* n [[buffer(1)]], device const packed_float2* uv [[buffer(2)]],
    constant float4x4& camera [[buffer(3)]], constant float3& shift [[buffer(4)]]) {
    Out o; o.clip=camera*float4(float3(p[i])+shift,1.0); o.n=n[i]; o.uv=uv[i]; return o;
}
fragment float4 finish(Out o [[stage_in]], texture2d<float> color [[texture(0)]],
    texture2d<float> orm [[texture(1)]], texture2d<float> emission [[texture(2)]]) {
    constexpr sampler smp(coord::normalized, address::clamp_to_edge, filter::nearest);
    float3 n=normalize(o.n), l=normalize(float3(.5,.8,-.65));
    float3 m=orm.sample(smp,o.uv).rgb, c=color.sample(smp,o.uv).rgb;
    float spec=pow(saturate(dot(n,normalize(l+float3(0,.2,-1)))),mix(48.0,4.0,m.g));
    return float4(c*(.23+.74*saturate(dot(n,l)))*m.r+spec*mix(.04,.66,m.b)+emission.sample(smp,o.uv).rgb,1);
}
fragment float4 windowTint(Out o [[stage_in]], constant float4& tint [[buffer(0)]]) {
    return float4(tint.rgb*(.78+.22*abs(normalize(o.n).y)),tint.a);
}
"""
let library = try device.makeLibrary(source: shader, options: nil)
func pipeline(_ glass: Bool) throws -> MTLRenderPipelineState {
    let d = MTLRenderPipelineDescriptor()
    d.vertexFunction = library.makeFunction(name: "meshVertex")
    d.fragmentFunction = library.makeFunction(name: glass ? "windowTint" : "finish")
    d.depthAttachmentPixelFormat = .depth32Float
    let c = d.colorAttachments[0]!
    c.pixelFormat = .bgra8Unorm
    c.isBlendingEnabled = glass
    c.sourceRGBBlendFactor = .sourceAlpha
    c.destinationRGBBlendFactor = .oneMinusSourceAlpha
    c.sourceAlphaBlendFactor = .one
    c.destinationAlphaBlendFactor = .oneMinusSourceAlpha
    return try device.makeRenderPipelineState(descriptor: d)
}
let opaquePSO = try pipeline(false), glassPSO = try pipeline(true)
func depthState(_ write: Bool) -> MTLDepthStencilState {
    let d = MTLDepthStencilDescriptor()
    d.depthCompareFunction = .lessEqual
    d.isDepthWriteEnabled = write
    return device.makeDepthStencilState(descriptor: d)!
}
let depthWrite = depthState(true), depthRead = depthState(false)
func target(_ format: MTLPixelFormat, _ storage: MTLStorageMode) -> MTLTexture {
    let t = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: format, width: width, height: height, mipmapped: false)
    t.usage = .renderTarget
    t.storageMode = storage
    return device.makeTexture(descriptor: t)!
}
let colorTarget = target(.bgra8Unorm,.shared), depthTarget = target(.depth32Float,.private)
let pass = MTLRenderPassDescriptor()
pass.colorAttachments[0].texture = colorTarget
pass.colorAttachments[0].loadAction = .clear
pass.colorAttachments[0].storeAction = .store
pass.colorAttachments[0].clearColor = MTLClearColorMake(8.0/255,16.0/255,24.0/255,1)
pass.depthAttachment.texture = depthTarget
pass.depthAttachment.clearDepth = 1
pass.depthAttachment.loadAction = .clear
pass.depthAttachment.storeAction = .dontCare

func camera(_ eye: V3, _ aim: V3, _ fov: Float) -> simd_float4x4 {
    let z = simd_normalize(eye-aim), x = simd_normalize(simd_cross(V3(0,1,0),z)), y = simd_cross(z,x)
    let view = simd_float4x4(rows: [V4(x,-simd_dot(x,eye)),V4(y,-simd_dot(y,eye)),
                                    V4(z,-simd_dot(z,eye)),V4(0,0,0,1)])
    let fy = 1/tan(fov * .pi / 360), fx = fy*Float(height)/Float(width)
    let near: Float = 0.025, far: Float = 90, depth = far/(near-far)
    let projection = simd_float4x4(rows: [V4(fx,0,0,0),V4(0,fy,0,0),V4(0,0,depth,near*depth),V4(0,0,-1,0)])
    return projection*view
}

struct Draw {
    var position, normal, uv, indices, count: Int
    var type: MTLIndexType
    var translation: V3
    var tinted: Bool
}

func measure(_ file: URL) throws -> Record {
    let data = try Data(contentsOf: file)
    func uint(_ at: Int) -> Int {
        data.withUnsafeBytes { Int(UInt32(littleEndian: $0.loadUnaligned(fromByteOffset: at, as: UInt32.self))) }
    }
    precondition(uint(0) == 0x46546C67 && uint(4) == 2)
    let jsonEnd = 20+uint(12)
    let gltf = try JSONSerialization.jsonObject(with: data.subdata(in: 20..<jsonEnd)) as! Record
    let bin = data.subdata(in: (jsonEnd+8)..<data.count)
    let buffer = bin.withUnsafeBytes { device.makeBuffer(bytes: $0.baseAddress!,length: $0.count,options: .storageModeShared)! }
    let access = gltf["accessors"] as! [Record], views = gltf["bufferViews"] as! [Record]
    let nodes = gltf["nodes"] as! [Record], meshes = gltf["meshes"] as! [Record]
    let mats = gltf["materials"] as! [Record], images = gltf["images"] as! [Record]
    let loader = MTKTextureLoader(device: device)
    var textures = [String: MTLTexture]()
    for image in images {
        let v = views[image["bufferView"] as! Int], start = v["byteOffset"] as? Int ?? 0
        let name = image["name"] as! String
        textures[name] = try loader.newTexture(data: bin.subdata(in: start..<(start+(v["byteLength"] as! Int))),
            options: [.SRGB: name != "EX_ORM", .textureUsage: MTLTextureUsage.shaderRead.rawValue])
    }
    func offset(_ id: Int) -> Int {
        let a = access[id], v = views[a["bufferView"] as! Int]
        precondition(v["byteStride"] == nil)
        return (v["byteOffset"] as? Int ?? 0)+(a["byteOffset"] as? Int ?? 0)
    }
    var draws = [Draw]()
    var tint = V4(0,0,0,0)
    for node in nodes {
        precondition(node["children"] == nil && node["rotation"] == nil && node["scale"] == nil && node["matrix"] == nil)
        let mesh = meshes[node["mesh"] as! Int], pos = node["translation"] as? [NSNumber] ?? [0,0,0]
        for primitive in mesh["primitives"] as! [Record] {
            let attrs = primitive["attributes"] as! [String:Int], idx = primitive["indices"] as! Int
            let material = mats[primitive["material"] as! Int], glass = material["alphaMode"] as? String == "BLEND"
            if glass {
                let pbr = material["pbrMetallicRoughness"] as! Record, rgba = pbr["baseColorFactor"] as! [NSNumber]
                tint = V4(rgba[0].floatValue,rgba[1].floatValue,rgba[2].floatValue,rgba[3].floatValue)
            }
            let type = access[idx]["componentType"] as! Int
            precondition(type == 5123 || type == 5125)
            draws.append(Draw(position: offset(attrs["POSITION"]!), normal: offset(attrs["NORMAL"]!),
                uv: offset(attrs["TEXCOORD_0"]!), indices: offset(idx), count: access[idx]["count"] as! Int,
                type: type == 5123 ? .uint16 : .uint32, translation: V3(pos[0].floatValue,pos[1].floatValue,pos[2].floatValue), tinted: glass))
        }
    }
    precondition(draws.count == 47 && draws.filter{$0.tinted}.count == 1 && textures.count == 3)
    let ordered = draws.filter{!$0.tinted}+draws.filter{$0.tinted}
    var result = Record()
    for (view,projection) in [("exterior",camera(V3(10.8,9.2,-20.4),V3(0,6.65,0),38)),
                              ("pilot",camera(V3(-0.76,7.65,-0.82),V3(-0.53,7.12,-3.45),63))] {
        var times = [Double](), matrix = projection
        for frame in 0..<(warmup+sampleCount) {
            let command = queue.makeCommandBuffer()!, enc = command.makeRenderCommandEncoder(descriptor: pass)!
            enc.setVertexBytes(&matrix,length: MemoryLayout<simd_float4x4>.stride,index: 3)
            for (i,id) in ["EX_Color","EX_ORM","EX_Emission"].enumerated(){enc.setFragmentTexture(textures[id]!,index: i)}
            enc.setRenderPipelineState(opaquePSO)
            enc.setDepthStencilState(depthWrite)
            for d in ordered {
                if d.tinted {
                    enc.setRenderPipelineState(glassPSO)
                    enc.setDepthStencilState(depthRead)
                    enc.setFragmentBytes(&tint,length: MemoryLayout<V4>.stride,index: 0)
                }
                var shift = d.translation
                enc.setVertexBytes(&shift,length: MemoryLayout<V3>.stride,index: 4)
                for (i,offset) in [d.position,d.normal,d.uv].enumerated(){enc.setVertexBuffer(buffer,offset: offset,index: i)}
                enc.drawIndexedPrimitives(type: .triangle,indexCount: d.count,indexType: d.type,indexBuffer: buffer,indexBufferOffset: d.indices)
            }
            enc.endEncoding()
            command.commit()
            command.waitUntilCompleted()
            precondition(command.status == .completed && command.gpuEndTime > command.gpuStartTime)
            if frame >= warmup { times.append(1000*(command.gpuEndTime-command.gpuStartTime)) }
        }
        var pixels = [UInt8](repeating: 0,count: width*height*4)
        pixels.withUnsafeMutableBytes {colorTarget.getBytes($0.baseAddress!,bytesPerRow: width*4,
            from: MTLRegionMake2D(0,0,width,height),mipmapLevel: 0)}
        var covered = 0
        for i in stride(from: 0,to: pixels.count,by: 4) {
            if abs(Int(pixels[i])-24)+abs(Int(pixels[i+1])-16)+abs(Int(pixels[i+2])-8)>7 {covered+=1}
        }
        precondition(covered>1000)
        result[view]=["samples_ms":times,"covered_pixels":covered] as Record
    }
    result["triangles"]=draws.reduce(0){ $0+$1.count/3 }
    result["draws"]=draws.count
    return result
}

var runs = [Int: [String: [Record]]]()
for round in 0..<rounds {
    for slot in 0..<4 {
        let g = 1+(round+slot)%4
        let model = g==1 ? art.deletingLastPathComponent().appendingPathComponent("Explorer") : art.appendingPathComponent("G\(g)")
        for level in [2,3] {
            let run = try measure(model.appendingPathComponent("Exports/Explorer_LOD\(level).glb"))
            runs[g,default: [:]]["lod\(level)",default: []].append(run)
        }
    }
}
for g in 1...4 {
    let dir = art.appendingPathComponent("G\(g)")
    var data: Record = ["generation":g, "gpu":device.name, "resolution":[width,height],
        "scope":"Isolated spacecraft draw pass on macOS Metal", "physical_android":false,
        "samples_per_view":sampleCount*rounds,"warmup_frames_per_round":warmup,"rotated_order_rounds":rounds]
    for (level, series) in runs[g]! {
        var summary = series[0]
        for view in ["exterior","pilot"] {
            let snapshots = series.map{$0[view] as! Record}
            let times = snapshots.flatMap{$0["samples_ms"] as! [Double]}.sorted()
            summary[view] = ["gpu_pass_ms_p50":times[times.count/2],"gpu_pass_ms_p95":times[(times.count-1)*95/100],
                             "covered_pixels":snapshots[0]["covered_pixels"]!]
        }
        data[level] = summary
    }
    let json = try JSONSerialization.data(withJSONObject:data,options:[.prettyPrinted,.sortedKeys])
    try json.write(to:dir.appendingPathComponent("Checks/MacMetalAsset.json"),options:.atomic)
    print("G\(g) LOD2 and LOD3 measured on \(device.name)")
}
