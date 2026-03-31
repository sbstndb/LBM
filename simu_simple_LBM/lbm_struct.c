/********************  HEADERS  *********************/
#include <stdlib.h>
#include <stdio.h>
#include "lbm_struct.h"

/*******************  FUNCTION  *********************/
void Mesh_init( Mesh * mesh, int width, int height )
{
	int k;
	size_t plane_elems = (size_t)width * height;

	mesh->width = width;
	mesh->height = height;

	//single contiguous allocation for all 9 planes (MPI-friendly)
	if( posix_memalign( (void**)&mesh->block, 64, plane_elems * DIRECTIONS * sizeof(double) ) != 0 )
	{
		perror( "posix_memalign" );
		abort();
	}

	//carve planes from the block
	for (k = 0; k < DIRECTIONS; k++)
		mesh->planes[k] = mesh->block + k * plane_elems;
}

/*******************  FUNCTION  *********************/
void Mesh_release( Mesh *mesh )
{
	mesh->width = 0;
	mesh->height = 0;
	free( mesh->block );
	mesh->block = NULL;
	int k;
	for (k = 0; k < DIRECTIONS; k++)
		mesh->planes[k] = NULL;
}

/*******************  FUNCTION  *********************/
void lbm_mesh_type_t_init( lbm_mesh_type_t * meshtype, int width, int height )
{
	meshtype->width = width;
	meshtype->height = height;
	meshtype->types = malloc( (width + 2) * height * sizeof( lbm_cell_type_t ) );
	if( meshtype->types == NULL )
	{
		perror( "malloc" );
		abort();
	}
}

/*******************  FUNCTION  *********************/
void lbm_mesh_type_t_release( lbm_mesh_type_t * mesh )
{
	mesh->width = 0;
	mesh->height = 0;
	free( mesh->types );
	mesh->types = NULL;
}

/*******************  FUNCTION  *********************/
void fatal(const char * message)
{
	fprintf(stderr,"FATAL ERROR : %s\n",message);
	abort();
}
