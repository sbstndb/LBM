/********************  HEADERS  *********************/
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "lbm_config.h"
#include "lbm_struct.h"
#include "lbm_phys.h"
#include "lbm_comm.h"

/********************** CONSTS **********************/
#if DIRECTIONS == 9 && DIMENSIONS == 2
const Vector direction_matrix[DIRECTIONS] = {
	{+0.0,+0.0},
	{+1.0,+0.0}, {+0.0,+1.0}, {-1.0,+0.0}, {+0.0,-1.0},
	{+1.0,+1.0}, {-1.0,+1.0}, {-1.0,-1.0}, {+1.0,-1.0}
};
#else
#error Need to defined adapted direction matrix.
#endif

#if DIRECTIONS == 9
const double equil_weight[DIRECTIONS] = {
	4.0/9.0 ,
	1.0/9.0 , 1.0/9.0 , 1.0/9.0 , 1.0/9.0,
	1.0/36.0, 1.0/36.0, 1.0/36.0, 1.0/36.0
};
const int opposite_of[DIRECTIONS] = { 0, 3, 4, 1, 2, 7, 8, 5, 6 };
#else
#error Need to defined adapted equibirium distribution function
#endif

/*******************  FUNCTION  *********************/
double get_vect_norme_2(const Vector vect1,const Vector vect2)
{
	int k;
	double res = 0.0;
	for ( k = 0 ; k < DIMENSIONS ; k++)
		res += vect1[k] * vect2[k];
	return res;
}

/*******************  FUNCTION  *********************/
double get_cell_density_soa(const Mesh *mesh, int x, int y)
{
	const int idx = x * mesh->height + y;
	return mesh->planes[0][idx] + mesh->planes[1][idx] + mesh->planes[2][idx]
	     + mesh->planes[3][idx] + mesh->planes[4][idx] + mesh->planes[5][idx]
	     + mesh->planes[6][idx] + mesh->planes[7][idx] + mesh->planes[8][idx];
}

/*******************  FUNCTION  *********************/
void get_cell_velocity_soa(Vector v, const Mesh *mesh, int x, int y, double density)
{
	const int idx = x * mesh->height + y;
	double inv = 1.0 / density;
	double f1=mesh->planes[1][idx], f2=mesh->planes[2][idx];
	double f3=mesh->planes[3][idx], f4=mesh->planes[4][idx], f5=mesh->planes[5][idx];
	double f6=mesh->planes[6][idx], f7=mesh->planes[7][idx], f8=mesh->planes[8][idx];
	v[0] = (f1 - f3 + f5 - f6 - f7 + f8) * inv;
	v[1] = (f2 - f4 + f5 + f6 - f7 - f8) * inv;
}

/*******************  FUNCTION  *********************/
double compute_equilibrium_profile(Vector velocity,double density,int direction)
{
	double v2 = get_vect_norme_2(velocity,velocity);
	double p = get_vect_norme_2(direction_matrix[direction],velocity);
	double p2 = p * p;
	double feq = 1.0 + (3.0 * p) + ((9.0/2.0) * p2) - ((3.0/2.0) * v2);
	feq *= equil_weight[direction] * density;
	return feq;
}

/*******************  FUNCTION  *********************/
double helper_compute_poiseuille(int i,int size)
{
	double y = (double)(i - 1);
	double L = (double)(size - 1);
	return 4.0 * INFLOW_MAX_VELOCITY / ( L * L ) * ( L * y - y * y );
}

/*******************  FUNCTION  *********************/
void compute_bounce_back_soa(Mesh *mesh, int x, int y)
{
	const int idx = x * mesh->height + y;
	double tmp;
	//swap 1 <-> 3
	tmp = mesh->planes[1][idx]; mesh->planes[1][idx] = mesh->planes[3][idx]; mesh->planes[3][idx] = tmp;
	//swap 2 <-> 4
	tmp = mesh->planes[2][idx]; mesh->planes[2][idx] = mesh->planes[4][idx]; mesh->planes[4][idx] = tmp;
	//swap 5 <-> 7
	tmp = mesh->planes[5][idx]; mesh->planes[5][idx] = mesh->planes[7][idx]; mesh->planes[7][idx] = tmp;
	//swap 6 <-> 8
	tmp = mesh->planes[6][idx]; mesh->planes[6][idx] = mesh->planes[8][idx]; mesh->planes[8][idx] = tmp;
}

/*******************  FUNCTION  *********************/
void compute_inflow_zou_he_soa(Mesh *mesh, int x, int y, int id_y)
{
	const int idx = x * mesh->height + y;
	double f0=mesh->planes[0][idx], f2=mesh->planes[2][idx], f3=mesh->planes[3][idx];
	double f4=mesh->planes[4][idx], f6=mesh->planes[6][idx], f7=mesh->planes[7][idx];

	double v = helper_compute_poiseuille(id_y, mesh->height);
	double density = (f0 + f2 + f4 + 2*(f3 + f6 + f7)) / (1.0 - v);

	mesh->planes[1][idx] = f3;
	mesh->planes[5][idx] = f7 - 0.5*(f2 - f4) + (1.0/6.0)*(density * v);
	mesh->planes[8][idx] = f6 + 0.5*(f2 - f4) + (1.0/6.0)*(density * v);
}

/*******************  FUNCTION  *********************/
void compute_outflow_zou_he_soa(Mesh *mesh, int x, int y)
{
	const int idx = x * mesh->height + y;
	double f0=mesh->planes[0][idx], f1=mesh->planes[1][idx], f2=mesh->planes[2][idx];
	double f4=mesh->planes[4][idx], f5=mesh->planes[5][idx], f8=mesh->planes[8][idx];

	const double density = 1.0;
	double v = -1.0 + (1.0/density) * (f0 + f2 + f4 + 2*(f1 + f5 + f8));

	mesh->planes[3][idx] = f1 - (2.0/3.0)*density*v;
	mesh->planes[7][idx] = f5 + 0.5*(f2 - f4) - (1.0/6.0)*(density*v);
	mesh->planes[6][idx] = f8 + 0.5*(f4 - f2) - (1.0/6.0)*(density*v);
}

/*******************  FUNCTION  *********************/
void special_cells(Mesh * mesh, lbm_mesh_type_t * mesh_type, const lbm_comm_t * mesh_comm)
{
	int i,j;
	#ifdef _OPENMP
	#pragma omp parallel for private(j) schedule(guided)
	#endif
	for( i = 1 ; i < mesh->width - 1 ; i++ )
	{
		for( j = 1 ; j < mesh->height - 1 ; j++)
		{
			switch (*( lbm_cell_type_t_get_cell( mesh_type , i, j) ))
			{
				case CELL_FUILD:
					break;
				case CELL_BOUNCE_BACK:
					compute_bounce_back_soa(mesh, i, j);
					break;
				case CELL_LEFT_IN:
					compute_inflow_zou_he_soa(mesh, i, j, j + mesh_comm->y);
					break;
				case CELL_RIGHT_OUT:
					compute_outflow_zou_he_soa(mesh, i, j);
					break;
			}
		}
	}
}

/*******************  FUNCTION  *********************/
/**
 * Collision kernel - SoA layout.
 * j-loop is stride-1 in each plane -> vectorizable.
**/
void collision(Mesh * __restrict__ mesh_out, const Mesh * __restrict__ mesh_in)
{
	const int W = mesh_in->width;
	const int H = mesh_in->height;
	const double RELAX = RELAX_PARAMETER;
	int i, j;

	for (i = 1; i < W - 1; i++)
	{
		const int base = i * H;
		const double * __restrict__ p0=mesh_in->planes[0]+base;
		const double * __restrict__ p1=mesh_in->planes[1]+base;
		const double * __restrict__ p2=mesh_in->planes[2]+base;
		const double * __restrict__ p3=mesh_in->planes[3]+base;
		const double * __restrict__ p4=mesh_in->planes[4]+base;
		const double * __restrict__ p5=mesh_in->planes[5]+base;
		const double * __restrict__ p6=mesh_in->planes[6]+base;
		const double * __restrict__ p7=mesh_in->planes[7]+base;
		const double * __restrict__ p8=mesh_in->planes[8]+base;
		double * __restrict__ o0=mesh_out->planes[0]+base;
		double * __restrict__ o1=mesh_out->planes[1]+base;
		double * __restrict__ o2=mesh_out->planes[2]+base;
		double * __restrict__ o3=mesh_out->planes[3]+base;
		double * __restrict__ o4=mesh_out->planes[4]+base;
		double * __restrict__ o5=mesh_out->planes[5]+base;
		double * __restrict__ o6=mesh_out->planes[6]+base;
		double * __restrict__ o7=mesh_out->planes[7]+base;
		double * __restrict__ o8=mesh_out->planes[8]+base;

		#pragma GCC ivdep
		for (j = 1; j < H - 1; j++)
		{
			double f0=p0[j],f1=p1[j],f2=p2[j],f3=p3[j],f4=p4[j];
			double f5=p5[j],f6=p6[j],f7=p7[j],f8=p8[j];

			double density = f0+f1+f2+f3+f4+f5+f6+f7+f8;
			double inv_rho = 1.0 / density;
			double vx = (f1-f3+f5-f6-f7+f8) * inv_rho;
			double vy = (f2-f4+f5+f6-f7-f8) * inv_rho;
			double v2 = vx*vx + vy*vy;
			double p, feq;

			feq = (1.0 - 1.5*v2) * (4.0/9.0) * density;
			o0[j] = f0 - RELAX*(f0 - feq);

			p=vx; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
			o1[j] = f1 - RELAX*(f1 - feq);

			p=vy; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
			o2[j] = f2 - RELAX*(f2 - feq);

			p=-vx; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
			o3[j] = f3 - RELAX*(f3 - feq);

			p=-vy; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
			o4[j] = f4 - RELAX*(f4 - feq);

			p=vx+vy; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
			o5[j] = f5 - RELAX*(f5 - feq);

			p=-vx+vy; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
			o6[j] = f6 - RELAX*(f6 - feq);

			p=-vx-vy; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
			o7[j] = f7 - RELAX*(f7 - feq);

			p=vx-vy; feq = (1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
			o8[j] = f8 - RELAX*(f8 - feq);
		}
	}
}

/*******************  FUNCTION  *********************/
/**
 * Propagation - SoA layout.
 * Each direction is an independent plane. Streaming = memcpy with offset.
**/
void propagation(Mesh * __restrict__ mesh_out, const Mesh * __restrict__ mesh_in)
{
	const int W = mesh_out->width;
	const int H = mesh_out->height;
	const int inner_h = H - 2;
	int i;

	// Direction offsets: pull from (i-dx, j-dy) for direction (dx,dy)
	// k=0: (0,0)   k=1:(+1,0)   k=2:(0,+1)   k=3:(-1,0)   k=4:(0,-1)
	// k=5:(+1,+1)  k=6:(-1,+1)  k=7:(-1,-1)  k=8:(+1,-1)

	for (i = 1; i < W - 1; i++)
	{
		const int dst = i*H + 1;

		//k=0: same position
		memcpy(&mesh_out->planes[0][dst], &mesh_in->planes[0][dst], inner_h*sizeof(double));
		//k=1: pull from (i-1, j)
		memcpy(&mesh_out->planes[1][dst], &mesh_in->planes[1][(i-1)*H+1], inner_h*sizeof(double));
		//k=2: pull from (i, j-1)
		memcpy(&mesh_out->planes[2][dst], &mesh_in->planes[2][i*H+0], inner_h*sizeof(double));
		//k=3: pull from (i+1, j)
		memcpy(&mesh_out->planes[3][dst], &mesh_in->planes[3][(i+1)*H+1], inner_h*sizeof(double));
		//k=4: pull from (i, j+1)
		memcpy(&mesh_out->planes[4][dst], &mesh_in->planes[4][i*H+2], inner_h*sizeof(double));
		//k=5: pull from (i-1, j-1)
		memcpy(&mesh_out->planes[5][dst], &mesh_in->planes[5][(i-1)*H+0], inner_h*sizeof(double));
		//k=6: pull from (i+1, j-1)
		memcpy(&mesh_out->planes[6][dst], &mesh_in->planes[6][(i+1)*H+0], inner_h*sizeof(double));
		//k=7: pull from (i+1, j+1)
		memcpy(&mesh_out->planes[7][dst], &mesh_in->planes[7][(i+1)*H+2], inner_h*sizeof(double));
		//k=8: pull from (i-1, j+1)
		memcpy(&mesh_out->planes[8][dst], &mesh_in->planes[8][(i-1)*H+2], inner_h*sizeof(double));
	}
}

/*******************  FUNCTION  *********************/
/**
 * Fused stream-then-collide kernel - SoA layout with cache tiling.
 *
 * All source pointers are pre-shifted so j-loop accesses are uniform [j],
 * enabling GCC auto-vectorization. The i-loop is tiled in blocks of TILE_W
 * columns so that the working set fits in L2 cache.
 *
 * Working set per tile: 2 meshes × 9 planes × TILE_W cols × H × 8 bytes
 * With TILE_W=8, H=162: 2×9×8×162×8 = 186 KB < L2 (256 KB).
**/
#define TILE_W 8

void fused_collision_propagation(Mesh * __restrict__ mesh_out,
                                 const Mesh * __restrict__ mesh_in)
{
	const int W = mesh_out->width;
	const int H = mesh_out->height;
	const double RELAX = RELAX_PARAMETER;
	const int jstart = 1;
	const int jend = H - 1;
	int i0, i, j;

	//tiled i-loop, parallelized across tiles
	#ifdef _OPENMP
	#pragma omp parallel for schedule(static) private(i, j)
	#endif
	for (i0 = 1; i0 < W - 1; i0 += TILE_W)
	{
		const int iend = (i0 + TILE_W < W - 1) ? i0 + TILE_W : W - 1;

		for (i = i0; i < iend; i++)
		{
			//pre-shifted source pointers: all accesses become ptr[j] (stride-1)
			//k=0: from (i, j)     -> planes[0] + i*H,     offset 0
			//k=1: from (i-1, j)   -> planes[1] + (i-1)*H, offset 0
			//k=2: from (i, j-1)   -> planes[2] + i*H - 1, offset -1
			//k=3: from (i+1, j)   -> planes[3] + (i+1)*H, offset 0
			//k=4: from (i, j+1)   -> planes[4] + i*H + 1, offset +1
			//k=5: from (i-1, j-1) -> planes[5] + (i-1)*H - 1
			//k=6: from (i+1, j-1) -> planes[6] + (i+1)*H - 1
			//k=7: from (i+1, j+1) -> planes[7] + (i+1)*H + 1
			//k=8: from (i-1, j+1) -> planes[8] + (i-1)*H + 1
			const double * __restrict__ s0 = mesh_in->planes[0] + i*H;
			const double * __restrict__ s1 = mesh_in->planes[1] + (i-1)*H;
			const double * __restrict__ s2 = mesh_in->planes[2] + i*H - 1;
			const double * __restrict__ s3 = mesh_in->planes[3] + (i+1)*H;
			const double * __restrict__ s4 = mesh_in->planes[4] + i*H + 1;
			const double * __restrict__ s5 = mesh_in->planes[5] + (i-1)*H - 1;
			const double * __restrict__ s6 = mesh_in->planes[6] + (i+1)*H - 1;
			const double * __restrict__ s7 = mesh_in->planes[7] + (i+1)*H + 1;
			const double * __restrict__ s8 = mesh_in->planes[8] + (i-1)*H + 1;

			double * __restrict__ o0 = mesh_out->planes[0] + i*H;
			double * __restrict__ o1 = mesh_out->planes[1] + i*H;
			double * __restrict__ o2 = mesh_out->planes[2] + i*H;
			double * __restrict__ o3 = mesh_out->planes[3] + i*H;
			double * __restrict__ o4 = mesh_out->planes[4] + i*H;
			double * __restrict__ o5 = mesh_out->planes[5] + i*H;
			double * __restrict__ o6 = mesh_out->planes[6] + i*H;
			double * __restrict__ o7 = mesh_out->planes[7] + i*H;
			double * __restrict__ o8 = mesh_out->planes[8] + i*H;

			#pragma GCC ivdep
			for (j = jstart; j < jend; j++)
			{
				//all loads are now uniform ptr[j] (stride-1 vectorizable)
				double f0=s0[j], f1=s1[j], f2=s2[j], f3=s3[j], f4=s4[j];
				double f5=s5[j], f6=s6[j], f7=s7[j], f8=s8[j];

				double density = f0+f1+f2+f3+f4+f5+f6+f7+f8;
				double inv_rho = 1.0 / density;
				double vx = (f1-f3+f5-f6-f7+f8) * inv_rho;
				double vy = (f2-f4+f5+f6-f7-f8) * inv_rho;
				double v2 = vx*vx + vy*vy;
				double p, feq;

				feq=(1.0-1.5*v2)*(4.0/9.0)*density;
				o0[j] = f0 - RELAX*(f0-feq);

				p=vx; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
				o1[j] = f1 - RELAX*(f1-feq);

				p=vy; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
				o2[j] = f2 - RELAX*(f2-feq);

				p=-vx; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
				o3[j] = f3 - RELAX*(f3-feq);

				p=-vy; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/9.0)*density;
				o4[j] = f4 - RELAX*(f4-feq);

				p=vx+vy; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
				o5[j] = f5 - RELAX*(f5-feq);

				p=-vx+vy; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
				o6[j] = f6 - RELAX*(f6-feq);

				p=-vx-vy; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
				o7[j] = f7 - RELAX*(f7-feq);

				p=vx-vy; feq=(1.0+3.0*p+4.5*p*p-1.5*v2)*(1.0/36.0)*density;
				o8[j] = f8 - RELAX*(f8-feq);
			}
		}
	}
}
