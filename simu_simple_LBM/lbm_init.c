/********************  HEADERS  *********************/
#include <mpi.h>
#include <assert.h>
#include "lbm_phys.h"
#include "lbm_init.h"

/*******************  FUNCTION  *********************/
void init_cond_velocity_0_density_1(Mesh * mesh)
{
	int i,j,k;
	assert(mesh != NULL);
	for ( i = 0 ; i < mesh->width ; i++)
		for ( j = 0 ; j < mesh->height ; j++)
			for ( k = 0 ; k < DIRECTIONS ; k++)
				Mesh_set(mesh, i, j, k, equil_weight[k]);
}

/*******************  FUNCTION  *********************/
void setup_init_state_circle_obstacle(Mesh * mesh, lbm_mesh_type_t * mesh_type, const lbm_comm_t * mesh_comm)
{
	int i,j;
	for ( i = mesh_comm->x; i < mesh->width + mesh_comm->x ; i++)
		for ( j = mesh_comm->y ; j < mesh->height + mesh_comm->y ; j++)
			if ( ((i-OBSTACLE_X)*(i-OBSTACLE_X)) + ((j-OBSTACLE_Y)*(j-OBSTACLE_Y)) <= OBSTACLE_R * OBSTACLE_R )
				*( lbm_cell_type_t_get_cell( mesh_type, i - mesh_comm->x, j - mesh_comm->y) ) = CELL_BOUNCE_BACK;
}

/*******************  FUNCTION  *********************/
void setup_init_state_global_poiseuille_profile(Mesh * mesh, lbm_mesh_type_t * mesh_type,const lbm_comm_t * mesh_comm)
{
	int i,j,k;
	Vector v = {0.0,0.0};
	const double density = 1.0;

	for ( i = 0 ; i < mesh->width ; i++)
	{
		for ( j = 0 ; j < mesh->height ; j++)
		{
			v[0] = helper_compute_poiseuille(j + mesh_comm->y, MESH_HEIGHT);
			*( lbm_cell_type_t_get_cell( mesh_type, i, j) ) = CELL_FUILD;
			for ( k = 0 ; k < DIRECTIONS ; k++)
				Mesh_set(mesh, i, j, k, compute_equilibrium_profile(v, density, k));
		}
	}
}

/*******************  FUNCTION  *********************/
void setup_init_state_border(Mesh * mesh, lbm_mesh_type_t * mesh_type, const lbm_comm_t * mesh_comm)
{
	int i,j,k;
	Vector v = {0.0,0.0};
	const double density = 1.0;

	if( mesh_comm->left_id == -1 )
		for ( j = 1 ; j < mesh->height - 1 ; j++)
			*( lbm_cell_type_t_get_cell( mesh_type, 1, j) ) = CELL_LEFT_IN;

	if( mesh_comm->right_id == -1 )
		for ( j = 1 ; j < mesh->height - 1 ; j++)
			*( lbm_cell_type_t_get_cell( mesh_type, mesh->width - 2, j) ) = CELL_RIGHT_OUT;

	if (mesh_comm->top_id == -1)
		for ( i = 0 ; i < mesh->width ; i++)
			for ( k = 0 ; k < DIRECTIONS ; k++) {
				Mesh_set(mesh, i, 0, k, compute_equilibrium_profile(v, density, k));
				*( lbm_cell_type_t_get_cell( mesh_type, i, 0) ) = CELL_BOUNCE_BACK;
			}

	if (mesh_comm->bottom_id == -1)
		for ( i = 0 ; i < mesh->width ; i++)
			for ( k = 0 ; k < DIRECTIONS ; k++) {
				Mesh_set(mesh, i, mesh->height - 1, k, compute_equilibrium_profile(v, density, k));
				*( lbm_cell_type_t_get_cell( mesh_type, i, mesh->height - 1) ) = CELL_BOUNCE_BACK;
			}
}

/*******************  FUNCTION  *********************/
void setup_init_state(Mesh * mesh, lbm_mesh_type_t * mesh_type, const lbm_comm_t * mesh_comm)
{
	setup_init_state_global_poiseuille_profile(mesh,mesh_type,mesh_comm);
	setup_init_state_border(mesh,mesh_type,mesh_comm);
	setup_init_state_circle_obstacle(mesh,mesh_type, mesh_comm);
}
