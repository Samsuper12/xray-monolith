module;
#include <FS.h>
#include <Fmesh.h>
export module RV.Resources.RenderVisual.FProgressive;

import RV.Resources.RenderVisual.FVisual;

export class FProgressive : public FVisual
{
protected:
	FSlideWindowItem nSWI;
	FSlideWindowItem* xSWI;
	u32 last_lod;
public:
	FProgressive() : FVisual() {}
	virtual ~FProgressive() {}
	virtual void Render(float LOD) {} // LOD - Level Of Detail  [0.0f - min, 1.0f - max], -1 = Ignored
	virtual void Load(const char* N, IReader* data, u32 dwFlags) {FVisual::Load(N, data, dwFlags);}
	virtual void Copy(vkRender_Visual* pFrom) {}
	virtual void Release() {}
private:
	// FProgressive(const FProgressive& other) {}
	// void operator=(const FProgressive& other) {}
};