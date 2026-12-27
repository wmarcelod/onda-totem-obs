// So o que este filtro usa da biblioteca do OBS (obs.dll, 28 ou mais novo), declarado aqui para nao depender do codigo fonte dele.
// Quem inclui: nucleo.h e, por ele, casca.cpp e plugin.cpp. Os nomes das funcoes, a ordem dos campos e os numeros tem de ser os do OBS.
#pragma once
#include <cstddef>
#include <cstdint>

#define OBS_DLL extern "C" __declspec(dllimport)     // uma funcao que vem de obs.dll
// tipos do OBS: aqui so passam ponteiros para eles
struct obs_source_t; struct obs_data_t; struct obs_properties_t; struct obs_property_t; struct obs_module_t;
struct gs_effect_t; struct gs_texrender_t; struct gs_stagesurf_t; struct gs_texture_t;
struct vec4 { alignas(16) float v[4]; };             // quatro numeros alinhados em 16 bytes; aqui, a cor que gs_clear recebe

// O que um filtro diz de si ao OBS: o nome, o tipo e as funcoes que o OBS chama. casca.cpp preenche e registra.
struct obs_source_info {                             // ate onde interessa: o registro recebe o tamanho
    const char *id; int type; uint32_t output_flags;
    const char *(*get_name)(void *);
    void *(*create)(obs_data_t *, obs_source_t *);
    void (*destroy)(void *);
    uint32_t (*get_width)(void *); uint32_t (*get_height)(void *);
    void (*get_defaults)(obs_data_t *);
    obs_properties_t *(*get_properties)(void *);
    void (*update)(void *, obs_data_t *);
    void (*activate)(void *); void (*deactivate)(void *); void (*show)(void *); void (*hide)(void *);
    void (*video_tick)(void *, float);
    void (*video_render)(void *, gs_effect_t *);
};
// Os numeros que o OBS da a cada opcao usada aqui, com nomes daqui: tipo de fonte, saida, formato de cor, profundidade, mistura, limpeza,
// tipo do campo de texto das opcoes e nivel da linha no log.
enum { TIPO_FILTRO = 1, SAIDA_VIDEO = 1 << 0, COR_BGRA = 5, SEM_PROFUNDIDADE = 0, MISTURA_ZERO = 0, MISTURA_UM = 1, LIMPA_COR = 1,
       TEXTO_COMUM = 0, TEXTO_SENHA = 1, TEXTO_AVISO = 3, LOG_AVISO = 200, LOG_NORMAL = 300 };

// obs_*: a fonte, os ajustes guardados e os campos da janela de opcoes. gs_*: desenhar a fonte numa textura e copiar a imagem para a
// memoria; obs_enter_graphics e obs_leave_graphics: para usar as gs_* fora da thread de video. os_gettime_ns: o relogio, em ns.
// blog: uma linha no log do OBS. obs_source_get_id: que tipo de captura e. Os de obs_get_*: a versao do OBS e quantos quadros ele desenhou e
// quantos atrasou, para o registro.
OBS_DLL void obs_register_source_s(const obs_source_info *, size_t);
OBS_DLL void obs_source_skip_video_filter(obs_source_t *);
OBS_DLL obs_source_t *obs_filter_get_target(const obs_source_t *);
OBS_DLL obs_source_t *obs_filter_get_parent(const obs_source_t *);
OBS_DLL uint32_t obs_source_get_base_width(obs_source_t *);
OBS_DLL uint32_t obs_source_get_base_height(obs_source_t *);
OBS_DLL void obs_source_video_render(obs_source_t *);
OBS_DLL obs_data_t *obs_source_get_settings(const obs_source_t *);
OBS_DLL void obs_data_release(obs_data_t *);
OBS_DLL const char *obs_property_name(obs_property_t *);
OBS_DLL const char *obs_data_get_string(obs_data_t *, const char *);
OBS_DLL void obs_data_set_default_string(obs_data_t *, const char *, const char *);
OBS_DLL bool obs_data_get_bool(obs_data_t *, const char *);
OBS_DLL void obs_data_set_default_bool(obs_data_t *, const char *, bool);
OBS_DLL obs_properties_t *obs_properties_create();
OBS_DLL obs_property_t *obs_properties_add_text(obs_properties_t *, const char *, const char *, int);
OBS_DLL obs_property_t *obs_properties_add_bool(obs_properties_t *, const char *, const char *);
OBS_DLL obs_property_t *obs_properties_add_button(obs_properties_t *, const char *, const char *, bool (*)(obs_properties_t *, obs_property_t *, void *));
OBS_DLL obs_property_t *obs_properties_get(obs_properties_t *, const char *);
OBS_DLL void obs_property_set_description(obs_property_t *, const char *);
OBS_DLL const char *obs_source_get_id(const obs_source_t *);
OBS_DLL const char *obs_get_version_string();
OBS_DLL uint32_t obs_get_total_frames();
OBS_DLL uint32_t obs_get_lagged_frames();
OBS_DLL void obs_enter_graphics();
OBS_DLL void obs_leave_graphics();
OBS_DLL gs_texrender_t *gs_texrender_create(int, int);
OBS_DLL void gs_texrender_destroy(gs_texrender_t *);
OBS_DLL void gs_texrender_reset(gs_texrender_t *);
OBS_DLL bool gs_texrender_begin(gs_texrender_t *, uint32_t, uint32_t);
OBS_DLL void gs_texrender_end(gs_texrender_t *);
OBS_DLL gs_texture_t *gs_texrender_get_texture(const gs_texrender_t *);
OBS_DLL gs_stagesurf_t *gs_stagesurface_create(uint32_t, uint32_t, int);
OBS_DLL void gs_stagesurface_destroy(gs_stagesurf_t *);
OBS_DLL bool gs_stagesurface_map(gs_stagesurf_t *, uint8_t **, uint32_t *);
OBS_DLL void gs_stagesurface_unmap(gs_stagesurf_t *);
OBS_DLL void gs_stage_texture(gs_stagesurf_t *, gs_texture_t *);
OBS_DLL void gs_clear(uint32_t, const vec4 *, float, uint8_t);
OBS_DLL void gs_ortho(float, float, float, float, float, float);
OBS_DLL void gs_blend_state_push();
OBS_DLL void gs_blend_state_pop();
OBS_DLL void gs_blend_function(int, int);
OBS_DLL uint64_t os_gettime_ns();
OBS_DLL void blog(int, const char *, ...);
