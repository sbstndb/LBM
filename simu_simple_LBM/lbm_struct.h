#ifndef LBM_STRUCT_H
#define LBM_STRUCT_H

/********************  HEADERS  *********************/
#include <stdint.h>
#include <stdio.h>
#include "lbm_config.h"

/********************** TYPEDEF *********************/
/** Représentation d'un vecteur pour la manipulation des vitesses macroscopiques. **/
typedef double Vector[DIMENSIONS];

/********************  STRUCT  **********************/
/**
 * SoA (Structure-of-Arrays) mesh layout.
 * 9 separate planes, one per direction. Each plane stores all cells
 * in column-major order: planes[k][x * height + y].
 * All planes are carved from a single contiguous block for MPI compatibility.
**/
typedef struct Mesh
{
	/** Single contiguous allocation for all 9 planes. **/
	double * block;
	/** Pointers into block for each direction plane. **/
	double * planes[DIRECTIONS];
	/** Largeur du maillage local (mailles fantome comprises). **/
	int width;
	/** Hauteur du maillage local (mailles fantome comprises). **/
	int height;
} Mesh;

/*********************  ENUM  ***********************/
typedef enum lbm_cell_type_e
{
	CELL_FUILD,
	CELL_BOUNCE_BACK,
	CELL_LEFT_IN,
	CELL_RIGHT_OUT
} lbm_cell_type_t;

/********************  STRUCT  **********************/
typedef struct lbm_mesh_type_s
{
	lbm_cell_type_t * types;
	int width;
	int height;
} lbm_mesh_type_t;

/********************  STRUCT  **********************/
typedef struct lbm_file_header_s
{
	uint32_t magick;
	uint32_t mesh_width;
	uint32_t mesh_height;
	uint32_t lines;
} lbm_file_header_t;

/********************  STRUCT  **********************/
typedef struct lbm_file_entry_s
{
	float v;
	float density;
} lbm_file_entry_t;

/********************  STRUCT  **********************/
typedef struct lbm_data_file_s
{
	FILE * fp;
	lbm_file_header_t header;
	lbm_file_entry_t * entries;
} lbm_data_file_t;

/*******************  FUNCTION  *********************/
void Mesh_init( Mesh * mesh, int width, int height );
void Mesh_release( Mesh * mesh );

/*******************  FUNCTION  *********************/
void lbm_mesh_type_t_init( lbm_mesh_type_t * mesh, int width, int height );
void lbm_mesh_type_t_release( lbm_mesh_type_t * mesh );

/*******************  FUNCTION  *********************/
void save_frame(FILE * fp, const Mesh * mesh);

/*******************  FUNCTION  *********************/
void fatal(const char * message);

/*******************  FUNCTION  *********************/
/** SoA accessors **/
static inline double Mesh_get(const Mesh *mesh, int x, int y, int k)
{
	return mesh->planes[k][x * mesh->height + y];
}

static inline void Mesh_set(Mesh *mesh, int x, int y, int k, double val)
{
	mesh->planes[k][x * mesh->height + y] = val;
}

/** Plane stride = height (number of y-cells per column) **/
static inline int Mesh_plane_stride(const Mesh *mesh)
{
	return mesh->height;
}

/** Total number of doubles across all planes (for MPI bulk transfer) **/
static inline int Mesh_total_doubles(const Mesh *mesh)
{
	return mesh->width * mesh->height * DIRECTIONS;
}

/*******************  FUNCTION  *********************/
static inline lbm_cell_type_t * lbm_cell_type_t_get_cell( const lbm_mesh_type_t * meshtype, int x, int y)
{
	return &meshtype->types[ x * meshtype->height + y];
}

#endif //LBM_STRUCT_H
