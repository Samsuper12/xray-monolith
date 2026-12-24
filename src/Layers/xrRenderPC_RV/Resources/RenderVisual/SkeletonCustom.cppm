module;
#include "FS.h"
#include "Kinematics.h"
#include "bone.h"
#include "cl_intersect.h"
#include "intrusive_ptr.h"
#include "smart_cast.h"
#include "xrsharedmem.h"
export module RV.Resources.RenderVisual.SkeletonCustom;
import RV.Resources.RenderVisual.FHierrarhyVisual;
import RV.Resources.RenderVisual.FVisual;

int psSkeletonUpdate = 32;
float ps_r__WallmarkTTL = 50.f;

export class CKinematics : public FHierrarhyVisual, public IKinematics {
  typedef FHierrarhyVisual inherited;
  // friend class CBoneData;
  // friend class CSkeletonX;
public:
  // template <typename T_vertex, typename T_buffer>
  // static BOOL pick_bone(T_buffer vertices, CKinematics *Parent,
  //                       IKinematics::pick_result &r, float dist,
  //                       const Fvector &S, const Fvector &D, u16 *indices,
  //                       CBoneData::FacesVec &faces) {
  //   for (CBoneData::FacesVecIt it = faces.begin(); it != faces.end(); it++) {
  //     u32 idx = (*it) * 3;
  //     for (u32 k = 0; k < 3; k++) {
  //       T_vertex &vert = vertices[indices[idx + k]];
  //       get_pos_bones(vert, r.tri[k], Parent);
  //     }
  //     float u, v;
  //     r.dist = flt_max;
  //     if (CDB::TestRayTri(S, D, r.tri, u, v, r.dist, true) && (r.dist <
  //     dist)) {
  //       r.normal.mknormal(r.tri[0], r.tri[1], r.tri[2]);
  //       return TRUE;
  //     };
  //   }
  //   return FALSE;
  // }

  template <typename T>
  static BOOL pick_bone(CKinematics *Parent, IKinematics::pick_result &r,
                        float dist, const Fvector &S, const Fvector &D,
                        FVisual *V, u16 *indices, CBoneData::FacesVec &faces) {
    // VERIFY(!"Not implemented");
    return FALSE;
  }

  // template <typename T>
  // BOOL pick_bone(CKinematics *Parent, IKinematics::pick_result &r, float
  // dist,
  //                const Fvector &S, const Fvector &D, Fvisual *V, u16
  //                *indices, CBoneData::FacesVec &faces) {
  //   T *vertices;
  //   CHK_DX(V->p_rm_Vertices->Lock(V->vBase, V->vCount, (void **)&vertices,
  //                                 D3DLOCK_READONLY));
  //   bool intersect =
  //       !!pick_bone<T, T *>(vertices, Parent, r, dist, S, D, indices, faces);
  //   CHK_DX(V->p_rm_Vertices->Unlock());
  //   return intersect;
  // }

  class CSkeletonWallmark
      : public intrusive_base // 4+4+4+12+4+16+16 = 60 + 4 = 64 + 4 = 68
  {
#pragma warning(pop)
    CKinematics *m_Parent;  // 4
    const Fmatrix *m_XForm; // 4
                            // TODO:
    // ref_shader m_Shader; // 4
    Fvector3 m_ContactPoint; // 12		model space
    float m_fTimeStart;      // 4
    float m_fTimeEnd;        // 4
  public:
#ifdef DEBUG
    u32 used_in_render;
#endif
    Fsphere m_LocalBounds; // 16		model space
    struct WMFace {
      Fvector3 vert[3];
      Fvector2 uv[3];
      u16 bone_id[3][4];
      float weight[3][3];
    };

    DEFINE_VECTOR(WMFace, WMFacesVec, WMFacesVecIt);
    WMFacesVec m_Faces; // 16
  public:
    Fsphere m_Bounds; // 16		world space
  public:
    CSkeletonWallmark(CKinematics *p, const Fmatrix *m,
                      /*ref_shader s, */ const Fvector &cp, float ts, float te)
        : m_Parent(p), m_XForm(m), /*m_Shader(s),*/ m_fTimeStart(ts),
          m_ContactPoint(cp), m_fTimeEnd(te) {
#ifdef DEBUG
      used_in_render = u32(-1);
#endif
    }

    ~CSkeletonWallmark()
#ifdef DEBUG
        ;
#else
    {
    }
#endif

    inline CKinematics *Parent() { return m_Parent; }
    inline u32 VCount() { return m_Faces.size() * 3; }
    inline bool Similar(/*ref_shader& sh,*/ const Fvector &cp, float eps) {
      return /*(m_Shader == sh) &&*/ m_ContactPoint.similar(cp, eps);
    }

    inline float TimeStart() { return m_fTimeStart; }
    inline float TimeEnd() { return m_fTimeEnd; }
    inline const Fmatrix *XFORM() { return m_XForm; }
    inline const Fvector3 &ContactPoint() { return m_ContactPoint; }
    // inline ref_shader Shader() { return m_Shader; }
  };

  DEFINE_VECTOR(intrusive_ptr<CSkeletonWallmark>, SkeletonWMVec,
                SkeletonWMVecIt);

  class CSkeletonX {
  protected:
    // enum { vertRenderFVF = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1 };

    enum {
      RM_SKINNING_SOFT,
      RM_SINGLE,
      RM_SKINNING_1B,
      RM_SKINNING_2B,
      RM_SKINNING_3B,
      RM_SKINNING_4B
    };

    CKinematics *Parent;              // setted up by parent
    ref_smem<vertBoned1W> Vertices1W; // shared
    ref_smem<vertBoned2W> Vertices2W; // shared
    ref_smem<vertBoned3W> Vertices3W; // shared
    ref_smem<vertBoned4W> Vertices4W; // shared
    ref_smem<u16> BonesUsed; // actual bones which have influence on vertices

    u16 RenderMode;
    u16 ChildIDX;

    // render-mode specifics
    union {
      struct {
        // soft-skinning only
        u32 cache_DiscardID;
        u32 cache_vCount;
        u32 cache_vOffset;
      };

      u32 RMS_boneid;    // single-bone-rendering
      u32 RMS_bonecount; // skinning, maximal bone ID
    };

    void _Copy(CSkeletonX *B) {
      Parent = NULL;
      ChildIDX = B->ChildIDX;
      Vertices1W = B->Vertices1W;
      Vertices2W = B->Vertices2W;
      Vertices3W = B->Vertices3W;
      Vertices4W = B->Vertices4W;
      BonesUsed = B->BonesUsed;

      // caution - overlapped (union)
      cache_DiscardID = B->cache_DiscardID;
      cache_vCount = B->cache_vCount;
      cache_vOffset = B->cache_vOffset;
      RenderMode = B->RenderMode;
      RMS_boneid = B->RMS_boneid;
      RMS_bonecount = B->RMS_bonecount;
    }
    void _Render_soft(/*ref_geom &hGeom,*/ u32 vCount, u32 iOffset,
                      u32 pCount) {}
    void _Render(/*ref_geom &hGeom,*/ u32 vCount, u32 iOffset, u32 pCount) {}
    void _Load(const char *N, IReader *data, u32 &dwVertCount) {}

    virtual void _Load_hw(FVisual &V, void *data) = 0;
    virtual void _CollectBoneFaces(FVisual *V, u32 iBase, u32 iCount) = 0;

    void _FillVerticesSoft1W(const Fmatrix &view, CSkeletonWallmark &wm,
                             const Fvector &normal, float size, u16 *indices,
                             CBoneData::FacesVec &faces) {
      VERIFY(*Vertices1W);
      for (CBoneData::FacesVecIt it = faces.begin(); it != faces.end(); it++) {
        Fvector p[3];
        u32 idx = (*it) * 3;
        CSkeletonWallmark::WMFace F;
        for (u32 k = 0; k < 3; k++) {
          vertBoned1W &vert = Vertices1W[indices[idx + k]];
          F.bone_id[k][0] = (u16)vert.matrix;
          F.bone_id[k][1] = F.bone_id[k][0];
          F.bone_id[k][2] = F.bone_id[k][0];
          F.bone_id[k][3] = F.bone_id[k][0];
          F.weight[k][0] = 0.f;
          F.weight[k][1] = 0.f;
          F.weight[k][2] = 0.f;

          const Fmatrix &xform =
              Parent->LL_GetBoneInstance(F.bone_id[k][0]).mRenderTransform;
          F.vert[k].set(vert.P);
          xform.transform_tiny(p[k], F.vert[k]);
        }
        Fvector test_normal;
        test_normal.mknormal(p[0], p[1], p[2]);
        float cosa = test_normal.dotproduct(normal);
        if (cosa < EPS)
          continue;
        if (CDB::TestSphereTri(wm.ContactPoint(), size, p)) {
          Fvector UV;
          for (u32 k = 0; k < 3; k++) {
            Fvector2 &uv = F.uv[k];
            view.transform_tiny(UV, p[k]);
            uv.x = (1 + UV.x) * .5f;
            uv.y = (1 - UV.y) * .5f;
          }
          wm.m_Faces.push_back(F);
        }
      }
    }
    void _FillVerticesSoft2W(const Fmatrix &view, CSkeletonWallmark &wm,
                             const Fvector &normal, float size, u16 *indices,
                             CBoneData::FacesVec &faces) {
      VERIFY(*Vertices2W);
      for (CBoneData::FacesVecIt it = faces.begin(); it != faces.end(); it++) {
        Fvector p[3];
        u32 idx = (*it) * 3;
        CSkeletonWallmark::WMFace F;
        for (u32 k = 0; k < 3; k++) {
          Fvector P0, P1;

          vertBoned2W &vert = Vertices2W[indices[idx + k]];
          F.bone_id[k][0] = vert.matrix0;
          F.bone_id[k][1] = vert.matrix1;
          F.bone_id[k][2] = F.bone_id[k][1];
          F.bone_id[k][3] = F.bone_id[k][1];
          F.weight[k][0] = vert.w;
          F.weight[k][1] = 0.f;
          F.weight[k][2] = 0.f;

          Fmatrix &xform0 =
              Parent->LL_GetBoneInstance(F.bone_id[k][0]).mRenderTransform;
          Fmatrix &xform1 =
              Parent->LL_GetBoneInstance(F.bone_id[k][1]).mRenderTransform;
          F.vert[k].set(vert.P);
          xform0.transform_tiny(P0, F.vert[k]);
          xform1.transform_tiny(P1, F.vert[k]);
          p[k].lerp(P0, P1, F.weight[k][0]);
        }
        Fvector test_normal;
        test_normal.mknormal(p[0], p[1], p[2]);
        float cosa = test_normal.dotproduct(normal);
        if (cosa < EPS)
          continue;
        if (CDB::TestSphereTri(wm.ContactPoint(), size, p)) {
          Fvector UV;
          for (u32 k = 0; k < 3; k++) {
            Fvector2 &uv = F.uv[k];
            view.transform_tiny(UV, p[k]);
            uv.x = (1 + UV.x) * .5f;
            uv.y = (1 - UV.y) * .5f;
          }
          wm.m_Faces.push_back(F);
        }
      }
    }
    void _FillVerticesSoft3W(const Fmatrix &view, CSkeletonWallmark &wm,
                             const Fvector &normal, float size, u16 *indices,
                             CBoneData::FacesVec &faces) {
      VERIFY(*Vertices3W);
      for (CBoneData::FacesVecIt it = faces.begin(); it != faces.end(); ++it) {
        Fvector p[3];
        u32 idx = (*it) * 3;
        CSkeletonWallmark::WMFace F;

        for (u32 k = 0; k < 3; k++) {
          const vertBoned3W &vert = Vertices3W[indices[idx + k]];
          F.bone_id[k][0] = vert.m[0];
          F.bone_id[k][1] = vert.m[1];
          F.bone_id[k][2] = vert.m[2];
          F.bone_id[k][3] = F.bone_id[k][2];
          F.weight[k][0] = vert.w[0];
          F.weight[k][1] = vert.w[1];
          F.weight[k][2] = 0.f;
          vert.get_pos(F.vert[k]);
          get_pos_bones(vert, p[k], Parent);
        }
        Fvector test_normal;
        test_normal.mknormal(p[0], p[1], p[2]);
        float cosa = test_normal.dotproduct(normal);
        if (cosa < EPS)
          continue;

        if (CDB::TestSphereTri(wm.ContactPoint(), size, p)) {
          Fvector UV;
          for (u32 k = 0; k < 3; k++) {
            Fvector2 &uv = F.uv[k];
            view.transform_tiny(UV, p[k]);
            uv.x = (1 + UV.x) * .5f;
            uv.y = (1 - UV.y) * .5f;
          }
          wm.m_Faces.push_back(F);
        }
      }
    }
    void _FillVerticesSoft4W(const Fmatrix &view, CSkeletonWallmark &wm,
                             const Fvector &normal, float size, u16 *indices,
                             CBoneData::FacesVec &faces) {
      VERIFY(*Vertices4W);
      for (CBoneData::FacesVecIt it = faces.begin(); it != faces.end(); ++it) {
        Fvector p[3];
        u32 idx = (*it) * 3;
        CSkeletonWallmark::WMFace F;

        for (u32 k = 0; k < 3; k++) {
          const vertBoned4W &vert = Vertices4W[indices[idx + k]];
          F.bone_id[k][0] = vert.m[0];
          F.bone_id[k][1] = vert.m[1];
          F.bone_id[k][2] = vert.m[2];
          F.bone_id[k][3] = vert.m[3];
          F.weight[k][0] = vert.w[0];
          F.weight[k][1] = vert.w[1];
          F.weight[k][2] = vert.w[2];
          vert.get_pos(F.vert[k]);
          get_pos_bones(vert, p[k], Parent);
        }
        Fvector test_normal;
        test_normal.mknormal(p[0], p[1], p[2]);
        float cosa = test_normal.dotproduct(normal);
        if (cosa < EPS)
          continue;

        if (CDB::TestSphereTri(wm.ContactPoint(), size, p)) {
          Fvector UV;
          for (u32 k = 0; k < 3; k++) {
            Fvector2 &uv = F.uv[k];
            view.transform_tiny(UV, p[k]);
            uv.x = (1 + UV.x) * .5f;
            uv.y = (1 - UV.y) * .5f;
          }
          wm.m_Faces.push_back(F);
        }
      }
    }

    void get_pos_bones(const vertBoned1W &v, Fvector &p, CKinematics *Parent) {
      const Fmatrix &xform =
          Parent->LL_GetBoneInstance((u16)v.matrix).mRenderTransform;
      xform.transform_tiny(p, v.P);
    }

    void get_pos_bones(const vertBoned2W &vert, Fvector &p,
                       CKinematics *Parent) {
      Fvector P0, P1;

      Fmatrix &xform0 =
          Parent->LL_GetBoneInstance(vert.matrix0).mRenderTransform;
      Fmatrix &xform1 =
          Parent->LL_GetBoneInstance(vert.matrix1).mRenderTransform;
      xform0.transform_tiny(P0, vert.P);
      xform1.transform_tiny(P1, vert.P);
      p.lerp(P0, P1, vert.w);
    }

    void get_pos_bones(const vertBoned3W &vert, Fvector &p,
                       CKinematics *Parent) {
      Fmatrix &M0 = Parent->LL_GetBoneInstance(vert.m[0]).mRenderTransform;
      Fmatrix &M1 = Parent->LL_GetBoneInstance(vert.m[1]).mRenderTransform;
      Fmatrix &M2 = Parent->LL_GetBoneInstance(vert.m[2]).mRenderTransform;

      Fvector P0, P1, P2;
      M0.transform_tiny(P0, vert.P);
      P0.mul(vert.w[0]);
      M1.transform_tiny(P1, vert.P);
      P1.mul(vert.w[1]);
      M2.transform_tiny(P2, vert.P);
      P2.mul(1.0f - vert.w[0] - vert.w[1]);

      p = P0;
      p.add(P1);
      p.add(P2);
    }

    void get_pos_bones(const vertBoned4W &vert, Fvector &p,
                       CKinematics *Parent) {
      Fmatrix &M0 = Parent->LL_GetBoneInstance(vert.m[0]).mRenderTransform;
      Fmatrix &M1 = Parent->LL_GetBoneInstance(vert.m[1]).mRenderTransform;
      Fmatrix &M2 = Parent->LL_GetBoneInstance(vert.m[2]).mRenderTransform;
      Fmatrix &M3 = Parent->LL_GetBoneInstance(vert.m[3]).mRenderTransform;

      Fvector P0, P1, P2, P3;
      M0.transform_tiny(P0, vert.P);
      P0.mul(vert.w[0]);
      M1.transform_tiny(P1, vert.P);
      P1.mul(vert.w[1]);
      M2.transform_tiny(P2, vert.P);
      P2.mul(vert.w[2]);
      M3.transform_tiny(P3, vert.P);
      P3.mul(1.0f - vert.w[0] - vert.w[1] - vert.w[2]);

      p = P0;
      p.add(P1);
      p.add(P2);
      p.add(P3);
    }

    virtual void _FillVerticesHW1W(const Fmatrix &view, CSkeletonWallmark &wm,
                                   const Fvector &normal, float size,
                                   FVisual *V, u16 *indices,
                                   CBoneData::FacesVec &faces) = 0;
    virtual void _FillVerticesHW2W(const Fmatrix &view, CSkeletonWallmark &wm,
                                   const Fvector &normal, float size,
                                   FVisual *V, u16 *indices,
                                   CBoneData::FacesVec &faces) = 0;
    virtual void _FillVerticesHW3W(const Fmatrix &view, CSkeletonWallmark &wm,
                                   const Fvector &normal, float size,
                                   FVisual *V, u16 *indices,
                                   CBoneData::FacesVec &faces) = 0;
    virtual void _FillVerticesHW4W(const Fmatrix &view, CSkeletonWallmark &wm,
                                   const Fvector &normal, float size,
                                   FVisual *V, u16 *indices,
                                   CBoneData::FacesVec &faces) = 0;
    virtual void _FillVertices(const Fmatrix &view, CSkeletonWallmark &wm,
                               const Fvector &normal, float size, FVisual *V,
                               u16 bone_id, u32 iBase, u32 iCount) = 0;

    BOOL _PickBoneSoft1W(IKinematics::pick_result &r, float range,
                         const Fvector &S, const Fvector &D, u16 *indices,
                         CBoneData::FacesVec &faces) {
      return false; /*pick_bone<vertBoned1W>(Vertices1W, Parent, r, range, S, D,
                       indices, faces);*/
    }
    BOOL _PickBoneSoft2W(IKinematics::pick_result &r, float range,
                         const Fvector &S, const Fvector &D, u16 *indices,
                         CBoneData::FacesVec &faces) {
      return false; /*pick_bone<vertBoned2W>(Vertices2W, Parent, r, range, S, D,
                       indices, faces); */
    }
    BOOL _PickBoneSoft3W(IKinematics::pick_result &r, float range,
                         const Fvector &S, const Fvector &D, u16 *indices,
                         CBoneData::FacesVec &faces) {
      return false; /*pick_bone<vertBoned3W>(Vertices3W, Parent, r, range, S, D,
                       indices, faces); */
    }
    BOOL _PickBoneSoft4W(IKinematics::pick_result &r, float range,
                         const Fvector &S, const Fvector &D, u16 *indices,
                         CBoneData::FacesVec &faces) {
      return false; /*pick_bone<vertBoned4W>(Vertices4W, Parent, r, range, S, D,
                       indices, faces);*/
    }

    virtual BOOL _PickBoneHW1W(IKinematics::pick_result &r, float range,
                               const Fvector &S, const Fvector &D, FVisual *V,
                               u16 *indices, CBoneData::FacesVec &faces) = 0;
    virtual BOOL _PickBoneHW2W(IKinematics::pick_result &r, float range,
                               const Fvector &S, const Fvector &D, FVisual *V,
                               u16 *indices, CBoneData::FacesVec &faces) = 0;
    virtual BOOL _PickBoneHW3W(IKinematics::pick_result &r, float range,
                               const Fvector &S, const Fvector &D, FVisual *V,
                               u16 *indices, CBoneData::FacesVec &faces) = 0;
    virtual BOOL _PickBoneHW4W(IKinematics::pick_result &r, float range,
                               const Fvector &S, const Fvector &D, FVisual *V,
                               u16 *indices, CBoneData::FacesVec &faces) = 0;

    virtual BOOL _PickBone(IKinematics::pick_result &r, float range,
                           const Fvector &S, const Fvector &D, FVisual *V,
                           u16 bone_id, u32 iBase, u32 iCount) = 0;

  public:
    BOOL has_visible_bones() {
      if (RM_SINGLE == RenderMode) {
        return Parent->LL_GetBoneVisible((u16)RMS_boneid);
      }

      for (u32 it = 0; it < BonesUsed.size(); it++)
        if (Parent->LL_GetBoneVisible(BonesUsed[it])) {
          return TRUE;
        }
      return FALSE;
    }

    //--DSR-- SilencerOverheat_start
    BOOL has_bone_id(u16 bone_id) {
      for (u32 it = 0; it < BonesUsed.size(); it++)
        if (BonesUsed[it] == bone_id) {
          return TRUE;
        }
      return FALSE;
    }
    //--DSR-- SilencerOverheat_end

    CSkeletonX() {
      Parent = 0;
      ChildIDX = u16(-1);
    }

    virtual void SetParent(CKinematics *K) { Parent = K; }
    virtual void AfterLoad(CKinematics *parent, u16 child_idx) = 0;
    virtual void EnumBoneVertices(SEnumVerticesCallback &C, u16 bone_id) = 0;
    virtual BOOL PickBone(IKinematics::pick_result &r, float dist,
                          const Fvector &start, const Fvector &dir,
                          u16 bone_id) = 0;
    virtual void FillVertices(const Fmatrix &view, CSkeletonWallmark &wm,
                              const Fvector &normal, float size,
                              u16 bone_id) = 0;

    // #if defined(USE_DX10) || defined(USE_DX11)
    //   protected:
    //     void _DuplicateIndices(const char *N, IReader *data);

    //     //	Index buffer replica since we can't read from index buffer in
    //     DX10 ref_smem<u16> m_Indices;
    // #endif //	USE_DX10
  };

  // #ifdef DEBUG
  // 	BOOL						dbg_single_use_marker;
  // #endif
  void Bone_Calculate(CBoneData *bd, Fmatrix *parent) {
    // xrCriticalSectionGuard g(UCalc_Mutex2);
    u16 SelfID = bd->GetSelfID();
    CBoneInstance &BONE_INST = LL_GetBoneInstance(SelfID);
    CLBone(bd, BONE_INST, parent, u8(-1));
    // Calculate children
    for (xr_vector<CBoneData *>::iterator C = bd->children.begin();
         C != bd->children.end(); C++)
      Bone_Calculate(*C, &BONE_INST.mTransform);
  }

  void CLBone(const CBoneData *bd, CBoneInstance &bi, const Fmatrix *parent,
              u8 channel_mask = (1 << 0)) {
    if (!bi.callback_overwrite())
      BuildBoneMatrix(bd, bi, parent, channel_mask);

    if (bi.callback())
      bi.callback()(&bi);

    bi.mRenderTransform.mul_43(bi.mTransform, bd->m2b_transform);
  }

  void BoneChain_Calculate(const CBoneData *bd, CBoneInstance &bi,
                           u8 mask_channel, bool ignore_callbacks) {
    u16 SelfID = bd->GetSelfID();
    // CBlendInstance& BLEND_INST	= LL_GetBlendInstance(SelfID);
    // CBlendInstance::BlendSVec &Blend = BLEND_INST.blend_vector();
    // ignore callbacks
    BoneCallback bc = bi.callback();
    BOOL ow = bi.callback_overwrite();
    if (ignore_callbacks) {
      bi.set_callback(bi.callback_type(), 0, bi.callback_param(), 0);
    }
    if (SelfID == LL_GetBoneRoot()) {
      CLBone(bd, bi, &Fidentity, mask_channel);
      // restore callback
      bi.set_callback(bi.callback_type(), bc, bi.callback_param(), ow);
      return;
    }
    u16 ParentID = bd->GetParentID();
    R_ASSERT(ParentID != BI_NONE);
    CBoneData *ParrentDT = &LL_GetData(ParentID);
    CBoneInstance parrent_bi = LL_GetBoneInstance(ParentID);
    BoneChain_Calculate(ParrentDT, parrent_bi, mask_channel, ignore_callbacks);
    CLBone(bd, bi, &parrent_bi.mTransform, mask_channel);
    // restore callback
    bi.set_callback(bi.callback_type(), bc, bi.callback_param(), ow);
  }
  void Bone_GetAnimPos(Fmatrix &pos, u16 id, u8 mask_channel,
                       bool ignore_callbacks) {
    R_ASSERT(id < LL_BoneCount());
    CBoneInstance bi = LL_GetBoneInstance(id);
    BoneChain_Calculate(&LL_GetData(id), bi, mask_channel, ignore_callbacks);
#ifndef MASTER_GOLD
    R_ASSERT(_valid(bi.mTransform));
#endif
    pos.set(bi.mTransform);
  }

  virtual void BuildBoneMatrix(const CBoneData *bd, CBoneInstance &bi,
                               const Fmatrix *parent,
                               u8 mask_channel = (1 << 0)) {
    if (LL_GetBoneVisible(bd->GetSelfID())) {
      bi.mTransform.mul_43(*parent, bd->bind_transform);
      bi.mTransformHidden.set(bi.mTransform);
    } else {
      bi.mTransform.c = (*parent).c;
      bi.mTransformHidden.mul_43(*parent, bd->bind_transform);
    }
  }

  virtual void OnCalculateBones() {}

public:
  vkRender_Visual *m_lod;

  // #ifdef OPTIMIZE_CALCULATE_BONES
  // 	inline bool canBeOptimized()
  // 	{
  // 		return spatialParent &&
  // spatialParent->canOptimizeCalculateBones();
  // 	}
  // #endif

protected:
  SkeletonWMVec wallmarks;
  u32 wm_frame;
  u32 CurrentFrame;
  Fmatrix Matrix_Prev;
  Fmatrix Matrix_Temp;

  // // Globals
  CInifile *pUserData;
  CBoneInstance *bone_instances; // bone instances
  vecBones *bones;               // all bones	(shared)
  u16 iRoot;                     // Root bone index

  // // Fast search
  accel *bone_map_N; // bones  associations	(shared)	- sorted by name
  accel *bone_map_P; // bones  associations	(shared)	- sorted by
                     // name-pointer

  BOOL Update_Visibility;
  u32 UCalc_Time;
  s32 UCalc_Visibox;
  bool UCalc_ThisFrame;

  xrCriticalSection UCalc_Mutex;
  xrCriticalSection UCalc_Mutex2;

  Flags64 visimask;
  Flags64 hidden_bones;

  CSkeletonX *LL_GetChild(u32 idx) {
    IRenderVisual *V = children[idx];
    CSkeletonX *B = fast_dynamic_cast<CSkeletonX *>(V);
    return B;
  }

  // internal functions
  virtual CBoneData *CreateBoneData(u16 ID) { return xr_new<CBoneData>(ID); }
  virtual void IBoneInstances_Create() {
    u32 size = bones->size();
    bone_instances = xr_alloc<CBoneInstance>(size);
    for (u32 i = 0; i < size; i++)
      bone_instances[i].construct();
  }
  virtual void IBoneInstances_Destroy() {
    if (bone_instances) {
      xr_free(bone_instances);
      bone_instances = NULL;
    }
  }
  void Visibility_Invalidate() { Update_Visibility = TRUE; };
  void Visibility_Update() {
    Update_Visibility = FALSE;
    // check visible
    for (u32 c_it = 0; c_it < children.size(); c_it++) {
      CSkeletonX *_c = fast_dynamic_cast<CSkeletonX *>(children[c_it]);
      VERIFY(_c);
      if (!_c->has_visible_bones()) {
        // move into invisible list
        children_invisible.push_back((vkRender_Visual *)children[c_it]);
        swap(children[c_it], children.back());
        children.pop_back();
        Update_Visibility = TRUE;
      }
    }

    // check invisible
    for (u32 _it = 0; _it < children_invisible.size(); _it++) {
      CSkeletonX *_c = fast_dynamic_cast<CSkeletonX *>(children_invisible[_it]);
      VERIFY(_c);
      if (_c->has_visible_bones()) {
        // move into visible list
        children.push_back(children_invisible[_it]);
        swap(children_invisible[_it], children_invisible.back());
        children_invisible.pop_back();
        Update_Visibility = TRUE;
      }
    }
  }

  //--DSR-- SilencerOverheat_start
  virtual IRenderVisual *GetVisualByBone(u16 bone_id) {
    for (u32 it = 0; it < children.size(); it++) {
      IRenderVisual *child = children[it];
      CSkeletonX *childSkel = smart_cast<CSkeletonX *>(child);
      if (childSkel->has_bone_id(bone_id)) {
        return child;
      }
    }
    return 0;
  }
  virtual IRenderVisual *GetVisualByBone(LPCSTR bone_name) {
    u16 bone_id = LL_BoneID(bone_name);
    if (bone_id != BI_NONE) {
      return GetVisualByBone(bone_id);
    }
    return 0;
  }
  //--DSR-- SilencerOverheat_end

  inline void iBuildGroups(CBoneData *B, U16Vec &tgt, u16 id, u16 &last_id) {
    if (B->IK_data.ik_flags.is(SJointIKData::flBreakable))
      id = ++last_id;
    tgt[B->GetSelfID()] = id;
    for (xr_vector<CBoneData *>::iterator bone_it = B->children.begin();
         bone_it != B->children.end(); bone_it++)
      iBuildGroups(*bone_it, tgt, id, last_id);
  }

  void LL_Validate() {
    BOOL bCheckBreakable = FALSE;
    for (u16 k = 0; k < LL_BoneCount(); k++) {
      if (LL_GetData(k).IK_data.ik_flags.is(SJointIKData::flBreakable) &&
          (LL_GetData(k).IK_data.type != jtNone)) {
        bCheckBreakable = TRUE;
        break;
      }
    }

    if (bCheckBreakable) {
      BOOL bValidBreakable = TRUE;

#pragma todo("container is created in stack!")
      xr_vector<xr_vector<u16>> groups;
      LL_GetBoneGroups(groups);

#pragma todo("container is created in stack!")
      xr_vector<u16> b_parts(LL_BoneCount(), BI_NONE);
      CBoneData *root = &LL_GetData(LL_GetBoneRoot());
      u16 last_id = 0;
      iBuildGroups(root, b_parts, 0, last_id);

      for (u16 g = 0; g < (u16)groups.size(); ++g) {
        xr_vector<u16> &group = groups[g];
        u16 bp_id = b_parts[group[0]];
        for (u32 b = 1; b < groups[g].size(); b++)
          if (bp_id != b_parts[groups[g][b]]) {
            bValidBreakable = FALSE;
            break;
          }
      }

      if (bValidBreakable == FALSE) {
        for (u16 k = 0; k < LL_BoneCount(); k++) {
          CBoneData &BD = LL_GetData(k);
          if (BD.IK_data.ik_flags.is(SJointIKData::flBreakable))
            BD.IK_data.ik_flags.set(SJointIKData::flBreakable, FALSE);
        }
        Msg("! ERROR: Invalid breakable object: '%s'", *dbg_name);
      }
    }
  }

public:
  UpdateCallback Update_Callback;
  void *Update_Callback_Param;

public:
  // wallmarks
  void AddWallmark(const Fmatrix *parent_xform, const Fvector3 &start,
                   const Fvector3 &dir, /*ref_shader shader,*/ float size,
                   float ttl = 0.f) {
    Fvector S, D, normal = {0, 0, 0};
    // transform ray from world to model
    Fmatrix P;
    P.invert(*parent_xform);
    P.transform_tiny(S, start);
    P.transform_dir(D, dir);
    // find pick point
    float dist = flt_max;
    BOOL picked = FALSE;

    DEFINE_VECTOR(Fobb, OBBVec, OBBVecIt);
    OBBVec cache_obb;
    cache_obb.resize(LL_BoneCount());
    IKinematics::pick_result r;
    r.normal = normal;
    r.dist = dist;
    for (u16 k = 0; k < LL_BoneCount(); k++) {
      CBoneData &BD = LL_GetData(k);
      if (LL_GetBoneVisible(k) &&
          !BD.shape.flags.is(SBoneShape::sfNoPickable)) {
        Fobb &obb = cache_obb[k];
        obb.transform(BD.obb, LL_GetBoneInstance(k).mTransform);
        if (CDB::TestRayOBB(S, D, obb))
          for (u32 i = 0; i < children.size(); i++) {
            if (LL_GetChild(i)->PickBone(r, dist, S, D, k)) {
              picked = TRUE;
              dist = r.dist;
              normal = r.normal;
              // dynamics set wallmarks bug fix
            }
          }
      }
    }
    if (!picked)
      return;

    // calculate contact point
    Fvector cp;
    cp.mad(S, D, dist);

    // collect collide boxes
    Fsphere test_sphere;
    test_sphere.set(cp, size);
    U16Vec test_bones;
    test_bones.reserve(LL_BoneCount());
    for (u16 k = 0; k < LL_BoneCount(); k++) {
      CBoneData &BD = LL_GetData(k);
      if (LL_GetBoneVisible(k) &&
          !BD.shape.flags.is(SBoneShape::sfNoPickable)) {
        Fobb &obb = cache_obb[k];
        if (CDB::TestSphereOBB(test_sphere, obb))
          test_bones.push_back(k);
      }
    }

    // find similar wm
    for (u32 wm_idx = 0; wm_idx < wallmarks.size(); wm_idx++) {
      intrusive_ptr<CSkeletonWallmark> &wm = wallmarks[wm_idx];
      if (wm->Similar(/*shader, */ cp, 0.02f)) {
        if (wm_idx < wallmarks.size() - 1)
          wm = wallmarks.back();
        wallmarks.pop_back();
        break;
      }
    }

    // ok. allocate wallmark
    intrusive_ptr<CSkeletonWallmark> wm = xr_new<CSkeletonWallmark>(
        this, parent_xform, /*shader, */ cp, 0 /*RDEVICE.fTimeGlobal*/,
        ttl ? ttl : ps_r__WallmarkTTL);
    wm->m_LocalBounds.set(cp, size * 2.f);
    wm->XFORM()->transform_tiny(wm->m_Bounds.P, cp);
    wm->m_Bounds.R = wm->m_LocalBounds.R;

    Fvector tmp;
    tmp.invert(D);
    normal.add(tmp).normalize();

    // build UV projection matrix
    Fmatrix mView, mRot;
    BuildMatrix(mView, 1 / (0.9f * size), normal, cp);
    mRot.rotateZ(::Random.randF(deg2rad(-20.f), deg2rad(20.f)));
    mView.mulA_43(mRot);

    // fill vertices
    for (u32 i = 0; i < children.size(); i++) {
      CSkeletonX *S = LL_GetChild(i);
      for (U16It b_it = test_bones.begin(); b_it != test_bones.end(); b_it++)
        S->FillVertices(mView, *wm, normal, size, *b_it);
    }

    wallmarks.push_back(wm);
  }

  void BuildMatrix(Fmatrix &mView, float invsz, const Fvector norm,
                   const Fvector &from) {
    // build projection
    Fmatrix mScale;
    Fvector at, up, right, y;
    at.sub(from, norm);
    y.set(0, 1, 0);
    if (_abs(norm.y) > .99f)
      y.set(1, 0, 0);
    right.crossproduct(y, norm);
    up.crossproduct(norm, right);
    mView.build_camera(from, at, up);
    mScale.scale(invsz, invsz, invsz);
    mView.mulA_43(mScale);
  }

  struct zero_wm_pred {
    bool operator()(const intrusive_ptr<CSkeletonWallmark> x) const {
      return x == 0;
    }
  };

  void CalculateWallmarks() {
    // if (!wallmarks.empty() && (wm_frame != RDEVICE.dwFrame)) {
    //   wm_frame = RDEVICE.dwFrame;
    //   bool need_remove = false;
    //   for (SkeletonWMVecIt it = wallmarks.begin(); it != wallmarks.end();
    //        it++) {
    //     intrusive_ptr<CSkeletonWallmark> &wm = *it;
    //     float w = wm->TimeEnd() == -1.f
    //                   ? 0.f
    //                   : (RDEVICE.fTimeGlobal - wm->TimeStart()) /
    //                   wm->TimeEnd();
    //     if (w < 1.f) {
    //       // append wm to WallmarkEngine
    //       if (::Render->ViewBase.testSphere_dirty(wm->m_Bounds.P,
    //                                               wm->m_Bounds.R))
    //         //::Render->add_SkeletonWallmark	(wm);
    //         ::RImplementation.add_SkeletonWallmark(wm);
    //     } else {
    //       // remove wallmark
    //       need_remove = true;
    //     }
    //   }
    //   if (need_remove) {
    //     SkeletonWMVecIt new_end =
    //         std::remove_if(wallmarks.begin(), wallmarks.end(),
    //         zero_wm_pred());
    //     wallmarks.erase(new_end, wallmarks.end());
    //   }
    // }
  }
  void
  RenderWallmark(intrusive_ptr<CSkeletonWallmark> wm /*, FVF::LIT *&verts*/) {
    // VERIFY(wm);
    // VERIFY(V);
    // VERIFY2(bones, "Invalid visual. Bones already released.");
    // VERIFY2(bone_instances, "Invalid visual. bone_instances already
    // deleted.");

    // if ((wm == 0) || (0 == bones) || (0 == bone_instances))
    //   return;

    // // skin vertices
    // for (u32 f_idx = 0; f_idx < wm->m_Faces.size(); f_idx++) {
    //   CSkeletonWallmark::WMFace F = wm->m_Faces[f_idx];
    //   float w = wm->TimeEnd() == -1.f
    //                 ? 0.f
    //                 : (RDEVICE.fTimeGlobal - wm->TimeStart()) /
    //                 wm->TimeEnd();
    //   for (u32 k = 0; k < 3; k++) {
    //     Fvector P;
    //     if (F.bone_id[k][0] == F.bone_id[k][1]) {
    //       // 1-link
    //       Fmatrix &xform0 =
    //           LL_GetBoneInstance(F.bone_id[k][0]).mRenderTransform;
    //       xform0.transform_tiny(P, F.vert[k]);
    //     } else if (F.bone_id[k][1] == F.bone_id[k][2]) {
    //       // 2-link
    //       Fvector P0, P1;
    //       Fmatrix &xform0 =
    //           LL_GetBoneInstance(F.bone_id[k][0]).mRenderTransform;
    //       Fmatrix &xform1 =
    //           LL_GetBoneInstance(F.bone_id[k][1]).mRenderTransform;
    //       xform0.transform_tiny(P0, F.vert[k]);
    //       xform1.transform_tiny(P1, F.vert[k]);
    //       P.lerp(P0, P1, F.weight[k][0]);
    //     } else if (F.bone_id[k][2] == F.bone_id[k][3]) {
    //       // 3-link
    //       Fvector P0, P1, P2;
    //       Fmatrix &xform0 =
    //           LL_GetBoneInstance(F.bone_id[k][0]).mRenderTransform;
    //       Fmatrix &xform1 =
    //           LL_GetBoneInstance(F.bone_id[k][1]).mRenderTransform;
    //       Fmatrix &xform2 =
    //           LL_GetBoneInstance(F.bone_id[k][2]).mRenderTransform;
    //       xform0.transform_tiny(P0, F.vert[k]);
    //       xform1.transform_tiny(P1, F.vert[k]);
    //       xform2.transform_tiny(P2, F.vert[k]);
    //       float w0 = F.weight[k][0];
    //       float w1 = F.weight[k][1];
    //       P0.mul(w0);
    //       P1.mul(w1);
    //       P2.mul(1 - w0 - w1);
    //       P = P0;
    //       P.add(P1);
    //       P.add(P2);
    //     } else {
    //       // 4-link
    //       Fvector PB[4];
    //       for (int i = 0; i < 4; ++i) {
    //         Fmatrix &xform =
    //             LL_GetBoneInstance(F.bone_id[k][i]).mRenderTransform;
    //         xform.transform_tiny(PB[i], F.vert[k]);
    //       }

    //       float s = 0.f;
    //       for (int i = 0; i < 3; ++i) {
    //         PB[i].mul(F.weight[k][i]);
    //         s += F.weight[k][i];
    //       }
    //       PB[3].mul(1 - s);

    //       P = PB[0];
    //       for (int i = 1; i < 4; ++i)
    //         P.add(PB[i]);
    //     }
    //     wm->XFORM()->transform_tiny(V->p, P);
    //     V->t.set(F.uv[k]);
    //     int aC = iFloor(w * 255.f);
    //     clamp(aC, 0, 255);
    //     V->color = color_rgba(128, 128, 128, aC);
    //     V++;
    //   }
    // }
    // wm->XFORM()->transform_tiny(wm->m_Bounds.P, wm->m_LocalBounds.P);
  }
  void ClearWallmarks() { wallmarks.clear(); }

public:
  bool PickBone(const Fmatrix &parent_xform, IKinematics::pick_result &r,
                float dist, const Fvector &start, const Fvector &dir,
                u16 bone_id) {
    Fvector S, D; // normal		= {0,0,0}
    // transform ray from world to model
    Fmatrix P;
    P.invert(parent_xform);
    P.transform_tiny(S, start);
    P.transform_dir(D, dir);
    for (u32 i = 0; i < children.size(); i++)
      if (LL_GetChild(i)->PickBone(r, dist, S, D, bone_id)) {
        parent_xform.transform_dir(r.normal);
        parent_xform.transform_tiny(r.tri[0]);
        parent_xform.transform_tiny(r.tri[1]);
        parent_xform.transform_tiny(r.tri[2]);
        return true;
      }
    return false;
  }
  virtual void EnumBoneVertices(SEnumVerticesCallback &C, u16 bone_id) {
    for (u32 i = 0; i < children.size(); i++)
      LL_GetChild(i)->EnumBoneVertices(C, bone_id);
  }

public:
  CKinematics() {
#ifdef DEBUG dbg_single_use_marker = FALSE;
#endif
    // TODO: fixme. Remove this later;
{
  pUserData = nullptr; bones = nullptr; bone_instances = nullptr;
    bone_map_N = bone_map_P = nullptr; m_lod = nullptr; iRoot = 0;
    Update_Callback = nullptr; Update_Callback_Param = nullptr;
    wm_frame = CurrentFrame = u32(-1); Update_Visibility = FALSE;
    UCalc_Time = 0; UCalc_Visibox = 0;
    m_is_original_lod = false; UCalc_ThisFrame = false;
}

    m_is_original_lod = false;
    UCalc_ThisFrame = false;
  }

  virtual ~CKinematics() {
    IBoneInstances_Destroy();
    // wallmarks
    ClearWallmarks();

    if (m_lod) {
      if (CKinematics *lod_kinematics =
              fast_dynamic_cast<CKinematics *>(m_lod)) {
        if (lod_kinematics->m_is_original_lod) {
          lod_kinematics->Release();
        }
      }

      xr_delete(m_lod);
    }
  }

  // Low level interface
  u16 LL_BoneID(LPCSTR B) {
    return BI_NONE;
    accel::iterator I =
        std::lower_bound(bone_map_N->begin(), bone_map_N->end(), B, pred_N);
    if (I == bone_map_N->end())
      return BI_NONE;
    if (0 != xr_strcmp(*(I->first), B))
      return BI_NONE;
    return u16(I->second);
  }

  static bool pred_N(const std::pair<shared_str, u32> &N, LPCSTR B) {
    return xr_strcmp(*N.first, B) < 0;
  }
  static bool pred_P(const std::pair<shared_str, u32> &N, const shared_str &B) {
    return N.first._get() < B._get();
  }

  u16 LL_BoneID(const shared_str &B) {
    return BI_NONE; 
    accel::iterator I =
        std::lower_bound(bone_map_P->begin(), bone_map_P->end(), B, pred_P);
    if (I == bone_map_P->end())
      return BI_NONE;
    if (I->first._get() != B._get())
      return BI_NONE;
    return u16(I->second);
  }

  LPCSTR LL_BoneName_dbg(u16 ID) {}

  CInifile *LL_UserData() { return pUserData; }

  accel *LL_Bones() { return bone_map_N; }

  inline CBoneInstance &LL_GetBoneInstance(u16 bone_id) {
    //FIXME:
    static CBoneInstance dummy = [] { CBoneInstance b; b.construct(); return b; }();
    if (!bone_instances || bone_id >= LL_BoneCount()) return dummy;
    return bone_instances[bone_id];


    // VERIFY(bone_id < LL_BoneCount());
    // VERIFY(bone_instances);
    // return bone_instances[bone_id];
  }

  inline const CBoneInstance &LL_GetBoneInstance(u16 bone_id) const {
    VERIFY(bone_id < LL_BoneCount());
    VERIFY(bone_instances);
    return bone_instances[bone_id];
  }

  CBoneData &LL_GetData(u16 bone_id) {
    VERIFY(bone_id < LL_BoneCount());
    VERIFY(bones);
    CBoneData &bd = *((*bones)[bone_id]);
    return bd;
  }

  virtual const IBoneData &GetBoneData(u16 bone_id) const {
    VERIFY(bone_id < LL_BoneCount());
    VERIFY(bones);
    CBoneData &bd = *((*bones)[bone_id]);
    return bd;
  }

  CBoneData *LL_GetBoneData(u16 bone_id) {
    VERIFY(bone_id < LL_BoneCount());
    VERIFY(bones);
    u32 sz = sizeof(vecBones);
    u32 sz1 = sizeof(((*bones)[bone_id])->children);
    Msg("sz: %d", sz);
    Msg("sz1: %d", sz1);
    CBoneData *bd = ((*bones)[bone_id]);
    return bd;
  }
  // FIXME:
  u16 LL_BoneCount() const { return bones ? u16(bones->size()) : 0; }//{ return u16(bones->size()); }

  u16 LL_VisibleBoneCount() {
    u64 F = visimask.flags & ((u64(1) << u64(LL_BoneCount())) - 1);
    return (u16)btwCount1(F);
  }

  inline Fmatrix &LL_GetTransform(u16 bone_id) {
    return LL_GetBoneVisible(bone_id)
               ? LL_GetBoneInstance(bone_id).mTransform
               : LL_GetBoneInstance(bone_id).mTransformHidden;
  }
  inline const Fmatrix &LL_GetTransform(u16 bone_id) const {
    return LL_GetBoneVisible(bone_id)
               ? LL_GetBoneInstance(bone_id).mTransform
               : LL_GetBoneInstance(bone_id).mTransformHidden;
  }
  inline Fmatrix &LL_GetTransform_R(u16 bone_id) {
    return LL_GetBoneInstance(bone_id).mRenderTransform;
  }
  // rendering only
  Fobb &LL_GetBox(u16 bone_id) {
    VERIFY(bone_id < LL_BoneCount());
    return (*bones)[bone_id]->obb;
  }

  inline static void RecursiveBindTransform(CKinematics *K,
                                            xr_vector<Fmatrix> &matrices,
                                            u16 bone_id,
                                            const Fmatrix &parent) {
                                              // FIXME:
                                              return;
    CBoneData &BD = K->LL_GetData(bone_id);
    Fmatrix &BM = matrices[bone_id];
    // Build matrix
    BM.mul_43(parent, BD.bind_transform);
    for (xr_vector<CBoneData *>::iterator C = BD.children.begin();
         C != BD.children.end(); C++)
      RecursiveBindTransform(K, matrices, (*C)->GetSelfID(), BM);
  }

  const Fbox &GetBox() const { return vis.box; }
  void LL_GetBindTransform(xr_vector<Fmatrix> &matrices) {
    matrices.resize(LL_BoneCount());
    RecursiveBindTransform(this, matrices, iRoot, Fidentity);
  }

  int LL_GetBoneGroups(xr_vector<xr_vector<u16>> &groups) {
    groups.resize(children.size());
    for (u16 bone_idx = 0; bone_idx < (u16)bones->size(); bone_idx++) {
      CBoneData *B = (*bones)[bone_idx];
      for (u32 child_idx = 0; child_idx < children.size(); child_idx++) {
        if (!B->child_faces[child_idx].empty()) {
          groups[child_idx].push_back(bone_idx);
        }
      }
    }
    return groups.size();
  }

  u16 LL_GetBoneRoot() { return iRoot; }

  void LL_SetBoneRoot(u16 bone_id) {
    VERIFY(bone_id < LL_BoneCount());
    iRoot = bone_id;
  }

  BOOL LL_GetBoneVisible(u16 bone_id) {
    VERIFY(bone_id < LL_BoneCount());
    return visimask.is(u64(1) << bone_id);
  }

  const BOOL LL_GetBoneVisible(u16 bone_id) const {
    VERIFY(bone_id < LL_BoneCount());
    return visimask.is(u64(1) << bone_id);
  }

  void LL_SetBoneVisible(u16 bone_id, BOOL val, BOOL bRecursive) {
    VERIFY(bone_id < LL_BoneCount());
    if (bone_id >= LL_BoneCount())
      return;
    u64 mask = u64(1) << bone_id;
    visimask.set(mask, val);
    if (!visimask.is(mask)) {
      bone_instances[bone_id].mTransformHidden =
          bone_instances[bone_id].mTransform;
      bone_instances[bone_id].mTransform.scale(0.f, 0.f, 0.f);
      u16 parent_id = LL_GetData(bone_id).GetParentID();
      if (parent_id < LL_BoneCount() && parent_id != BI_NONE)
        bone_instances[bone_id].mTransform.c =
            LL_GetBoneInstance(parent_id).mTransform.c;

      bone_instances[bone_id].mRenderTransform.mul_43(
          bone_instances[bone_id].mTransform, (*bones)[bone_id]->m2b_transform);
    } else {
      bone_instances[bone_id].mTransform =
          bone_instances[bone_id].mTransformHidden;
      CalculateBones_Invalidate();
    }

    if (bRecursive) {
      for (xr_vector<CBoneData *>::iterator C =
               (*bones)[bone_id]->children.begin();
           C != (*bones)[bone_id]->children.end(); C++)
        LL_SetBoneVisible((*C)->GetSelfID(), val, bRecursive);
    }
    Visibility_Invalidate();
  }

  u64 LL_GetBonesVisible() { return visimask.get(); }
  void LL_SetBonesVisible(u64 mask) {
    //FIXME:
    return;
    visimask.assign(0);
    for (u32 bone_id = 0; bone_id < bones->size(); bone_id++) {
      u64 bm = u64(1) << bone_id;
      if (mask & bm) {
        visimask.set(bm, TRUE);
      } else {
        bone_instances[bone_id].mTransformHidden =
            bone_instances[bone_id].mTransform;
        bone_instances[bone_id].mTransform.scale(0.f, 0.f, 0.f);

        u16 parent_id = LL_GetData((u16)bone_id).GetParentID();
        if (parent_id < LL_BoneCount() && parent_id != BI_NONE)
          bone_instances[bone_id].mTransform.c =
              LL_GetBoneInstance(parent_id).mTransform.c;

        bone_instances[bone_id].mRenderTransform.mul_43(
            bone_instances[bone_id].mTransform,
            (*bones)[bone_id]->m2b_transform);
      }
    }
    CalculateBones_Invalidate();
    Visibility_Invalidate();
  }

  // Main functionality
  virtual void CalculateBones(BOOL bForceExact = FALSE) {
    // TODO:
  }
  // Recalculate skeleton
  void CalculateBones_Invalidate() {
    UCalc_Time = 0x0;
    UCalc_Visibox = psSkeletonUpdate;
  }

  void Callback(UpdateCallback C, void *Param) {
    Update_Callback = C;
    Update_Callback_Param = Param;
  }

  //	Callback: data manipulation
  virtual void SetUpdateCallback(UpdateCallback pCallback) {
    Update_Callback = pCallback;
  }
  virtual void SetUpdateCallbackParam(void *pCallbackParam) {
    Update_Callback_Param = pCallbackParam;
  }

  virtual UpdateCallback GetUpdateCallback() { return Update_Callback; }
  virtual void *GetUpdateCallbackParam() { return Update_Callback_Param; }

  virtual bool NeedUCalc() { return UCalc_ThisFrame; }

  // debug
  // #ifdef DEBUG
  // 	void							DebugRender
  // (Fmatrix& XFORM); #endif
protected:
  virtual shared_str getDebugName() {
    // return dbg_name;
  }

public:
  // General "Visual" stuff
  virtual void Copy(vkRender_Visual *pFrom) {}
  virtual void Load(const char *N, IReader *data, u32 dwFlags) {
    inherited::Load(N, data, dwFlags);
  }
  virtual void Spawn() {}
  virtual void Depart() {}
  virtual void Release() {}

  virtual IKinematicsAnimated *dcast_PKinematicsAnimated() { return 0; }
  virtual IRenderVisual *dcast_RenderVisual() { return this; }
   virtual IKinematics *dcast_PKinematics() { return this; }
  //virtual CKinematics *dcast_PKinematics() { return this; }

  virtual u32 mem_usage(bool bInstance) {
    // 	u32 sz = sizeof(*this);
    // 	sz += bone_instances ? bone_instances->mem_usage() : 0;
    // 	if (!bInstance)
    // 	{
    // 		//			sz +=
    // pUserData?pUserData->mem_usage():0; 		for (vecBonesIt b_it =
    // bones->begin(); b_it != bones->end(); ++b_it) 			sz +=
    // sizeof(vecBones::value_type) + (*b_it)->mem_usage();
    // 	}
    // 	return sz;
  }

private:
  bool m_is_original_lod;
};
void CKinematics::CSkeletonX::AfterLoad(CKinematics* parent, u16 child_idx)
{
	SetParent(parent);
	ChildIDX = child_idx;
}