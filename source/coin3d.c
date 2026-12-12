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
static u16 *s_ibo = NULL;
static C3D_Tex s_tex;
static bool s_tex_loaded = false;

static bool s_ready = false;
static float s_anim_time = 0.0f;
static bool s_manual_step = false;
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
	s_ibo = (u16 *)linearAlloc(sizeof(s_coin_indices));
	if (!s_vbo || !s_ibo) {
		coin3d_release();
		return false;
	}

	memcpy(s_vbo, s_coin_verts, sizeof(s_coin_verts));
	memcpy(s_ibo, s_coin_indices, sizeof(s_coin_indices));
	GSPGPU_FlushDataCache(s_vbo, sizeof(s_coin_verts));
	GSPGPU_FlushDataCache(s_ibo, sizeof(s_coin_indices));

	if (C3D_TexInit(&s_tex, COIN_TEX_W, COIN_TEX_H, GPU_RGBA4)) {
		C3D_TexSetFilter(&s_tex, GPU_LINEAR, GPU_LINEAR);
		memcpy(s_tex.data, s_coin_tex_rgba4, sizeof(s_coin_tex_rgba4));
		C3D_TexFlush(&s_tex);
		s_tex_loaded = true;
	}

	s_anim_time = 0.0f;
	s_manual_step = false;
	s_last_ms = osGetTime();
	s_ready = true;
	return true;
}

void coin3d_release(void) {
	s_ready = false;
	if (s_vbo) { linearFree(s_vbo); s_vbo = NULL; }
	if (s_ibo) { linearFree(s_ibo); s_ibo = NULL; }
	if (s_tex_loaded) {
		C3D_TexDelete(&s_tex);
		s_tex_loaded = false;
	}
	if (s_dvlb) {
		shaderProgramFree(&s_prog);
		DVLB_Free(s_dvlb);
		s_dvlb = NULL;
	}
}

bool coin3d_is_ready(void) {
	return s_ready;
}

void coin3d_update(float dt) {
	if (!s_ready) return;
	if (dt < 0.0f || dt > 0.2f) dt = 0.016f;
	/* 略微放慢动画节奏，使开屏与待机展示更从容 */
	s_anim_time += dt * 0.85f;
	if (s_anim_time >= COIN_ANIM_DURATION) s_anim_time -= COIN_ANIM_DURATION;
	s_manual_step = true;
}

static void eval_anim(float t, float *out_hop_y, float *out_rot_y) {
	if (t <= s_coin_anim[0].t) {
		*out_hop_y = s_coin_anim[0].hop_y;
		*out_rot_y = s_coin_anim[0].rot_y;
		return;
	}
	int last = COIN_ANIM_FRAMES - 1;
	if (t >= s_coin_anim[last].t) {
		*out_hop_y = s_coin_anim[last].hop_y;
		*out_rot_y = s_coin_anim[last].rot_y;
		return;
	}
	int lo = 0, hi = last;
	while (lo + 1 < hi) {
		int mid = (lo + hi) >> 1;
		if (s_coin_anim[mid].t <= t) lo = mid;
		else hi = mid;
	}
	float span = s_coin_anim[hi].t - s_coin_anim[lo].t;
	float u = (span > 1e-6f) ? (t - s_coin_anim[lo].t) / span : 0.0f;
	*out_hop_y = s_coin_anim[lo].hop_y + (s_coin_anim[hi].hop_y - s_coin_anim[lo].hop_y) * u;
	*out_rot_y = s_coin_anim[lo].rot_y + (s_coin_anim[hi].rot_y - s_coin_anim[lo].rot_y) * u;
}

void coin3d_draw(void) {
	if (!s_ready && !coin3d_init()) return;

	if (!s_manual_step) {
		u64 now = osGetTime();
		float dt = (float)(now - s_last_ms) / 1000.0f;
		if (dt < 0.0f || dt > 0.2f) dt = 0.016f;
		s_last_ms = now;
		s_anim_time += dt * 0.85f;
		if (s_anim_time >= COIN_ANIM_DURATION) s_anim_time -= COIN_ANIM_DURATION;
	} else {
		s_last_ms = osGetTime();
		s_manual_step = false;
	}

	float hop_y = 0.0f, rot_y = 0.0f;
	eval_anim(s_anim_time, &hop_y, &rot_y);

	C2D_Flush();

	C3D_BindProgram(&s_program);

	C3D_AttrInfo *attrInfo = C3D_GetAttrInfo();
	AttrInfo_Init(attrInfo);
	AttrInfo_AddLoader(attrInfo, 0, GPU_FLOAT, 3); /* v0: position */
	AttrInfo_AddLoader(attrInfo, 1, GPU_FLOAT, 3); /* v1: normal */
	AttrInfo_AddLoader(attrInfo, 2, GPU_FLOAT, 2); /* v2: texcoord0 */

	C3D_BufInfo *bufInfo = C3D_GetBufInfo();
	BufInfo_Init(bufInfo);
	BufInfo_Add(bufInfo, s_vbo, sizeof(CoinVertex), 3, 0x210);

	C3D_TexEnv *env = C3D_GetTexEnv(0);
	C3D_TexEnvInit(env);
	if (s_tex_loaded) {
		C3D_TexBind(0, &s_tex);
		C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
		C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
	} else {
		C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
		C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
	}

	C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
	C3D_CullFace(GPU_CULL_NONE);

	C3D_Mtx proj, mv;
	Mtx_PerspTilt(&proj, C3D_AngleFromDegrees(38.0f), C3D_AspectRatioTop, 1.0f, 20.0f, false);
	Mtx_Identity(&mv);
	Mtx_Translate(&mv, 0.0f, -0.10f + hop_y, -4.4f, true);
	Mtx_RotateX(&mv, C3D_AngleFromDegrees(8.0f), true);
	Mtx_RotateY(&mv, rot_y, true);

	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_u_proj, &proj);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_u_mv, &mv);

	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_amb,  0.45f, 0.46f, 0.48f, 1.0f);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_diff, 0.58f, 0.58f, 0.60f, 1.0f);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, s_u_spec, 0.55f, 0.56f, 0.58f, 1.0f);
	C3D_DrawElements(GPU_TRIANGLES, COIN_IDX_COUNT, C3D_UNSIGNED_SHORT, s_ibo);

	/* 恢复 citro2d 2D 管线状态 */
	C2D_Prepare();
	C3D_CullFace(GPU_CULL_NONE);
	C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}
