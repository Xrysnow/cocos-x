#include "D3DAlpha.h"
#include <d3dcompiler.h>
#include <vector>
extern "C"
{
#include <libavutil/frame.h>
}

namespace video::d3d
{
	namespace
	{
		// Fullscreen triangle, no vertex buffers. Load the exact coverage byte
		// without filtering, YUV matrix conversion or range expansion.
		constexpr char shader[] = R"(
			Texture2D<float> mask : register(t0);
			float4 vs(uint id : SV_VertexID) : SV_Position
			{
				return float4(id == 1 ? 3 : -1, id == 2 ? -3 : 1, 0, 1);
			}
			float4 ps(float4 position : SV_Position) : SV_Target
			{
				return float4(0, 0, 0, mask.Load(int3(position.xy, 0)));
			}
		)";

		struct Bytecode
		{
			std::vector<BYTE> vs, ps;

			Bytecode()
			{
				// Keep the compiler optional for ordinary video and CPU fallback.
				auto library = LoadLibraryExW(D3DCOMPILER_DLL_W, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
				if (!library) return;
				auto compile = reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(library, "D3DCompile"));
				auto build = [&](const char* entry, const char* profile, std::vector<BYTE>& result) {
					Microsoft::WRL::ComPtr<ID3DBlob> blob;
					if (compile && SUCCEEDED(compile(shader, sizeof(shader) - 1, nullptr, nullptr, nullptr,
						entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, nullptr)))
					{
						const auto* data = static_cast<const BYTE*>(blob->GetBufferPointer());
						result.assign(data, data + blob->GetBufferSize());
					}
				};
				build("vs", "vs_4_0", vs);
				build("ps", "ps_4_0", ps);
				FreeLibrary(library);
			}
		};
	}

	bool AlphaPass::create(ID3D11Device* device, ID3D11Texture2D* output, UINT width, UINT height)
	{
		static const Bytecode code;
		if (code.vs.empty() || code.ps.empty()) return false;
		// Decoder arrays cannot be bound as shader resources. Use a single
		// reusable NV12 slice, padded to even dimensions for the chroma plane.
		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = (width + 1) & ~1u;
		desc.Height = (height + 1) & ~1u;
		desc.Format = DXGI_FORMAT_NV12;
		desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		D3D11_SHADER_RESOURCE_VIEW_DESC view{};
		view.Format = DXGI_FORMAT_R8_UNORM;
		view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		view.Texture2D.MipLevels = 1;
		CD3D11_BLEND_DESC blend(D3D11_DEFAULT);
		blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALPHA;
		viewport = {0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
		region = {0, 0, 0, desc.Width, desc.Height, 1};
		return SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &sample)) &&
			SUCCEEDED(device->CreateShaderResourceView(sample.Get(), &view, &luma)) &&
			SUCCEEDED(device->CreateRenderTargetView(output, nullptr, &target)) &&
			SUCCEEDED(device->CreateBlendState(&blend, &alphaOnly)) &&
			SUCCEEDED(device->CreateVertexShader(code.vs.data(), code.vs.size(), nullptr, &vertex)) &&
			SUCCEEDED(device->CreatePixelShader(code.ps.data(), code.ps.size(), nullptr, &pixel));
	}

	bool AlphaPass::draw(ID3D11DeviceContext* context, const AVFrame& mask) const
	{
		if (mask.format != AV_PIX_FMT_D3D11 || !mask.data[0]) return false;
		auto* texture = reinterpret_cast<ID3D11Texture2D*>(mask.data[0]);
		const auto slice = static_cast<UINT>(reinterpret_cast<uintptr_t>(mask.data[1]));
		D3D11_TEXTURE2D_DESC desc{};
		texture->GetDesc(&desc);
		if (desc.Format != DXGI_FORMAT_NV12 || desc.Width < region.right || desc.Height < region.bottom ||
			slice >= desc.ArraySize || desc.MipLevels != 1) return false;

		context->CopySubresourceRegion(sample.Get(), 0, 0, 0, 0, texture, slice, &region);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertex.Get(), nullptr, 0);
		context->RSSetViewports(1, &viewport);
		context->PSSetShader(pixel.Get(), nullptr, 0);
		context->PSSetShaderResources(0, 1, luma.GetAddressOf());
		context->OMSetBlendState(alphaOnly.Get(), nullptr, ~0u);
		context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
		context->Draw(3, 0);
		// This FFmpeg device is private to the player. Drop the bindings
		// before the next decode/copy or the handoff to Vulkan.
		context->OMSetRenderTargets(0, nullptr, nullptr);
		ID3D11ShaderResourceView* empty = nullptr;
		context->PSSetShaderResources(0, 1, &empty);
		context->OMSetBlendState(nullptr, nullptr, ~0u);
		return true;
	}
}
