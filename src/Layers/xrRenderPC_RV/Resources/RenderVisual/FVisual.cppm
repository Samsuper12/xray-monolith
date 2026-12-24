module;
#include <FS.h>
export module RV.Resources.RenderVisual.FVisual;
import RV.Resources.RenderVisual;


export class FVisual : public vkRender_Visual, public IRender_Mesh {
public:
  // IRender_Mesh *m_fast;

  virtual void Copy(vkRender_Visual *pFrom) {}
  virtual void Release() {}

  FVisual() : vkRender_Visual() {}
  virtual ~FVisual() {}

public:
  virtual void Render(
      float LOD) {} // LOD - Level Of Detail  [0.0f - min, 1.0f - max], Ignored ?
  virtual void Load(const char *N, IReader *data, u32 dwFlags) {
    vkRender_Visual::Load(N, data, dwFlags);
  }
};
