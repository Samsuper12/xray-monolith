module;
#include <FS.h>
#include <_stl_extensions.h>
export module RV.Resources.RenderVisual.FHierrarhyVisual;
import RV.Resources.RenderVisual;

export class FHierrarhyVisual : public vkRender_Visual {
public:
  xr_vector<IRenderVisual *> children;
  xr_vector<IRenderVisual *> children_invisible;
  BOOL bDontDelete;
  FHierrarhyVisual() : vkRender_Visual() {}

  virtual ~FHierrarhyVisual() {}

  virtual void Load(const char *N, IReader *data, u32 dwFlags) {
    vkRender_Visual::Load(N, data, dwFlags);
  }

  virtual void Copy(vkRender_Visual *pSrc) { vkRender_Visual::Copy(pSrc); }

  virtual void Release() {}
  virtual void MarkAsHot(bool is_hot) {}

  virtual xr_vector<IRenderVisual *> *get_children() {};
  virtual xr_vector<IRenderVisual *> *get_children_invisible() {};
};