#ifndef LBM_PHYS_H
#define LBM_PHYS_H

/********************  HEADERS  *********************/
#include "lbm_struct.h"
#include "lbm_comm.h"

/********************** CONSTS **********************/
extern const int opposite_of[DIRECTIONS];
extern const double equil_weight[DIRECTIONS];
extern const Vector direction_matrix[DIRECTIONS];

/*******************  FUNCTION  *********************/
double get_vect_norme_2(const Vector vect1,const Vector vect2);
double get_cell_density_soa(const Mesh *mesh, int x, int y);
void get_cell_velocity_soa(Vector v, const Mesh *mesh, int x, int y, double density);
double helper_compute_poiseuille(int i,int size);
double compute_equilibrium_profile(Vector velocity,double density,int direction);

/*******************  FUNCTION  *********************/
void special_cells(Mesh * mesh, lbm_mesh_type_t * mesh_type, const lbm_comm_t * mesh_comm);
void collision(Mesh * mesh_out,const Mesh * mesh_in);
void propagation(Mesh * mesh_out,const Mesh * mesh_in);
void fused_collision_propagation(Mesh * __restrict__ mesh_out, const Mesh * __restrict__ mesh_in);

#endif
