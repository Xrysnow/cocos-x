#pragma once
#include <d3d11.h>
#include <wrl/client.h>

struct AVFrame;

namespace video::d3d
{
	// The color processor and this pass write the same shared RGBA texture
	// within one keyed-mutex acquisition. Only the alpha channel is writable.
	class AlphaPass final
	{
	public:
		bool create(ID3D11Device* device, ID3D11Texture2D* output, UINT width, UINT height);
		bool draw(ID3D11DeviceContext* context, const AVFrame& mask) const;

	private:
		Microsoft::WRL::ComPtr<ID3D11Texture2D> sample;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> luma;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
		Microsoft::WRL::ComPtr<ID3D11BlendState> alphaOnly;
		Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex;
		Microsoft::WRL::ComPtr<ID3D11PixelShader> pixel;
		D3D11_VIEWPORT viewport{};
		D3D11_BOX region{};
	};
}
