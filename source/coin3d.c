#include "coin3d.h"
#include "coin_mesh.h"
#include "coin_shbin.h"
#include <citro2d.h>
#include <citro3d.h>
#include <string.h>

static DVLB_s *s_dvlb = NULL;
static shaderProgram_s s_prog;
static int s_u_proj = -1;
static int s_u_mv = -1;
static int s_u_amb = -1;
static int s_u_diff = -1;
static int s_u_spec = -1;

static CoinVertex *s_vbo = NULL;
static u16 *s_ibo_base = NULL;
static u16 *s_ibo_relief = NULL;
static bool s_ready = false;
static float s_angle = 0.0f;
static u64 s_last_ms = 0;

bool coin3d_init(void) {
	if (s_ready) return true;

	s_dvlb = DVLB_ParseFile((u32 *)coin_shbin, coin_shbin_size);
	if (!s_dvlb) return false;

	shaderProgramInit(&s_prog);
	if (R_FAILED(shaderProgramSetVsh(&s_prog, &s_dvlb->DVLE[0]))) {
		coin3d_release();
		return false;
	}

	s_u_proj = shaderInstanceGetUniformLocation(s_prog.vertexShader, "projection");
	s_u_mv   = shaderInstanceGetUniformLocation(s_prog.vertexShader, "modelView");
	s_u_amb  = shaderInstanceGetUniformLocation(s_prog.vertexShader, "matAmbient");
	s_u_diff = shaderInstanceGetUniformLocation(s_prog.vertexShader, "matDiffuse");
	s_u_spec = shaderInstanceGetUniformLocation(s_prog.vertexShader, "matSpec");

	s_vbo = (CoinVertex *)linearAlloc(sizeof(s_coin_verts));
	s_ibo_base = (u16 *)linearAlloc(sizeof(s_coin_idx_base));
	s_ibo_relief = (u16 *)linearAlloc(sizeof(s_coin_idx_relief));
	if (!s_vbo || !s_ibo_base || !s_ibo_relief) {
		coin3d_release();
		return false;
	}

	memcpy(s_vbo, s_coin_verts, sizeof(s_coin_verts));
	memcpy(s_ibo_base, s_coin_idx_base, sizeof(s_coin_idx_base));
	memcpy(s_ibo_relief, s_coin_idx_relief, sizeof(s_coin_idx_relief));
	GSPGPU_FlushDataCache(s_vbo, sizeof(s_coin_verts));
	GSPGPU_FlushDataCache(s_ibo_base, sizeof(s_coin_idx_base));
	GSPGPU_FlushDataCache(s_ibo_relief, sizeof(s_coin_idx_relief));

	s_last_ms = osGetTime();
	s_ready = true;
	return true;
}

void coin3d_release(void) {
	s_ready = false;
	if (s_vbo) { linearFree(s_vbo); s_vbo = NULL; }
	if (s_ibo_base) { linearFree(s_ibo_base); s_ibo_base = NULL; }
	if (s_ibo_relief) { linearFree(s_ibo_relief); s_ibo_relief = NULL; }
	if (s_dvlb) {
		shaderProgramFree(&s_prog);
		DVLB_Free(s_dvlb);
		s_dvlb = NULL;
	}
}

void coin3d_draw(void) {
	if (!s_ready && !coin3d_init()) return;

	u64 now = osGetTime();
	float dt = (float)(now - s_last_ms) / 1000.0f;
	if (dt < 0.0f || dt > 0.2f) dt = 0.016f;
	s_last_ms = now;
	s_angle += dt * 1.15f;

	C2D_Flush();

	C3D_BindProgram(&s_prog);

	C3D_AttrInfo *attrInfo = C3D_GetAttrInfo();
	AttrInfo_Init(attrInfo);
	AttrInfo_AddLoader(attrInfo, 0, GPU_FLOAT, 3); /* v0: position */
	AttrInfo_AddLoader(attrInfo, 1, GPU_FLOAT, 3); /* v1: normal */

	C3D_BufInfo *bufInfo = C3D_GetBufInfo();
	BufInfo_Init(bufInfo);
	BufInfo_Add(bufInfo, s_vbo, sizeof(CoinVertex), 2, 0x10);

	C3D_TexEnv *env = C3D_GetTexEnv(0);
	C3D_TexEnvInit(env);
	C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
	C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);

	C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
	C3D_CullFace(GPU_CULL_BACK_CCW);

	C3D_Mtx proj, mv;
	Mtx_PerspTilt(&proj, C3D_AngleFromDegrees(38.0f), C3D_AspectRatioTop, 1.0f, 20.0f, false);
	Mtx_Identity(&mv);
	Mtx_Translate(&mv, 0.0f, -0.08f, -4.4f, true);
	Mtx_RotateX(&mv, C3D_AngleFromDegrees(10.0f), true);
	Mtx_RotateY(&mv, s_angle, true);

	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_u_proj, &proj);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_u_mv, &mv);

	/* 1) CoinBase_BrushedGunmetal (深枪灰拉丝底盘) */
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_amb,  0.11f, 0.12f, 0.15f, 1.0f);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_diff, 0.24f, 0.27f, 0.31f, 1.0f);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_spec, 0.38f, 0.42f, 0.48f, 1.0f);
	C3D_DrawElements(GPU_TRIANGLES, COIN_IDX_BASE_COUNT, C3D_UNSIGNED_SHORT, s_ibo_base);

	/* 2) CoinRelief_PolishedSilver (亮抛光银四画「币」浮雕) */
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_amb,  0.28f, 0.30f, 0.34f, 1.0f);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_diff, 0.62f, 0.65f, 0.70f, 1.0f);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_spec, 0.85f, 0.88f, 0.94f, 1.0f);
	C3D_DrawElements(GPU_TRIANGLES, COIN_IDX_RELIEF_COUNT, C3D_UNSIGNED_SHORT, s_ibo_relief);

	/* 恢复 citro2d 2D 管线状态 */
	C2D_Prepare();
	C3D_CullFace(GPU_CULL_NONE);
	C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}
