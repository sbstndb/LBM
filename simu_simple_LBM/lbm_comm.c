/********************  HEADERS  *********************/
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lbm_comm.h"

/*******************  FUNCTION  *********************/
int lbm_helper_pgcd(int a, int b)
{
	int c;
	while(b!=0) { c = a % b; a = b; b = c; }
	return a;
}

/*******************  FUNCTION  *********************/
void lbm_comm_print( lbm_comm_t *mesh_comm )
{
	int rank;
	MPI_Comm_rank( MPI_COMM_WORLD, &rank );
	printf( " RANK %d ( LEFT %d RIGHT %d TOP %d BOTTOM %d ) ( POSITION %d %d ) (WH %d %d )\n", rank,
		mesh_comm->left_id, mesh_comm->right_id, mesh_comm->top_id, mesh_comm->bottom_id,
		mesh_comm->x, mesh_comm->y, mesh_comm->width, mesh_comm->height );
}

/*******************  FUNCTION  *********************/
int helper_get_rank_id(int nb_x,int nb_y,int rank_x,int rank_y)
{
	if (rank_x < 0 || rank_x >= nb_x) return -1;
	else if (rank_y < 0 || rank_y >= nb_y) return -1;
	else return (rank_x + rank_y * nb_x);
}

/*******************  FUNCTION  *********************/
void lbm_comm_init( lbm_comm_t * mesh_comm, int rank, int comm_size, int width, int height )
{
	int nb_x, nb_y, rank_x, rank_y;

	nb_y = lbm_helper_pgcd(comm_size,width);
	nb_x = comm_size / nb_y;

	assert(nb_x * nb_y == comm_size);
	if (height % nb_y != 0)
		fatal("Can't get a 2D cut for current problem size and number of processes.");

	rank_x = rank % nb_x;
	rank_y = rank / nb_x;

	mesh_comm->nb_x = nb_x;
	mesh_comm->nb_y = nb_y;
	mesh_comm->width = width / nb_x + 2;
	mesh_comm->height = height / nb_y + 2;
	mesh_comm->x = rank_x * width / nb_x;
	mesh_comm->y = rank_y * height / nb_y;

	mesh_comm->left_id  = helper_get_rank_id(nb_x,nb_y,rank_x-1,rank_y);
	mesh_comm->right_id = helper_get_rank_id(nb_x,nb_y,rank_x+1,rank_y);
	mesh_comm->top_id = helper_get_rank_id(nb_x,nb_y,rank_x,rank_y-1);
	mesh_comm->bottom_id = helper_get_rank_id(nb_x,nb_y,rank_x,rank_y+1);
	mesh_comm->corner_id[CORNER_TOP_LEFT] = helper_get_rank_id(nb_x,nb_y,rank_x-1,rank_y-1);
	mesh_comm->corner_id[CORNER_TOP_RIGHT] = helper_get_rank_id(nb_x,nb_y,rank_x+1,rank_y-1);
	mesh_comm->corner_id[CORNER_BOTTOM_LEFT] = helper_get_rank_id(nb_x,nb_y,rank_x-1,rank_y+1);
	mesh_comm->corner_id[CORNER_BOTTOM_RIGHT] = helper_get_rank_id(nb_x,nb_y,rank_x+1,rank_y+1);

	//buffer for vertical ghost exchange (pack/unpack non-contiguous rows)
	if (nb_y > 1)
		mesh_comm->buffer = malloc(sizeof(double) * DIRECTIONS * width / nb_x);
	else
		mesh_comm->buffer = NULL;

	#ifndef NDEBUG
	lbm_comm_print( mesh_comm );
	#endif
}

/*******************  FUNCTION  *********************/
void lbm_comm_release( lbm_comm_t * mesh_comm )
{
	mesh_comm->x = 0; mesh_comm->y = 0;
	mesh_comm->width = 0; mesh_comm->height = 0;
	mesh_comm->right_id = -1; mesh_comm->left_id = -1;
	if (mesh_comm->buffer != NULL) free(mesh_comm->buffer);
	mesh_comm->buffer = NULL;
}

/*******************  FUNCTION  *********************/
static inline int safe_rank(int r) { return (r == -1) ? MPI_PROC_NULL : r; }

/*******************  FUNCTION  *********************/
/**
 * SoA ghost exchange.
 * Horizontal: columns are contiguous within each plane. Send 9 messages per direction.
 * Vertical: non-contiguous across planes, pack into buffer.
 * Diagonal: single value per plane, pack 9 values.
**/
void lbm_comm_ghost_exchange(lbm_comm_t * mesh, Mesh *m)
{
	MPI_Status status;
	const int H = m->height;
	const int inner_h = H - 2;
	int k, x;

	//--- Horizontal: each plane's column is contiguous (stride H) ---
	for (k = 0; k < DIRECTIONS; k++)
	{
		//Left-right
		MPI_Sendrecv(
			&m->planes[k][(mesh->width-2)*H + 1], inner_h, MPI_DOUBLE, safe_rank(mesh->right_id), k,
			&m->planes[k][0*H + 1],               inner_h, MPI_DOUBLE, safe_rank(mesh->left_id),  k,
			MPI_COMM_WORLD, &status);
		//Right-left
		MPI_Sendrecv(
			&m->planes[k][1*H + 1],                inner_h, MPI_DOUBLE, safe_rank(mesh->left_id),  k+9,
			&m->planes[k][(mesh->width-1)*H + 1],  inner_h, MPI_DOUBLE, safe_rank(mesh->right_id), k+9,
			MPI_COMM_WORLD, &status);
	}

	//--- Vertical: pack from all planes into buffer ---
	if (mesh->bottom_id != -1 || mesh->top_id != -1) {
		int v_inner = m->width - 3;
		int v_count = v_inner * DIRECTIONS;
		double send_buf[v_count];

		//Top-to-bottom
		for (x = 0; x < v_inner; x++)
			for (k = 0; k < DIRECTIONS; k++)
				send_buf[x*DIRECTIONS+k] = m->planes[k][(x+1)*H + (H-2)];
		MPI_Sendrecv(
			send_buf,       v_count, MPI_DOUBLE, safe_rank(mesh->bottom_id), 18,
			mesh->buffer,   v_count, MPI_DOUBLE, safe_rank(mesh->top_id),    18,
			MPI_COMM_WORLD, &status);
		if (mesh->top_id != -1)
			for (x = 0; x < v_inner; x++)
				for (k = 0; k < DIRECTIONS; k++)
					m->planes[k][(x+1)*H + 0] = mesh->buffer[x*DIRECTIONS+k];

		//Bottom-to-top
		for (x = 0; x < v_inner; x++)
			for (k = 0; k < DIRECTIONS; k++)
				send_buf[x*DIRECTIONS+k] = m->planes[k][(x+1)*H + 1];
		MPI_Sendrecv(
			send_buf,       v_count, MPI_DOUBLE, safe_rank(mesh->top_id),    19,
			mesh->buffer,   v_count, MPI_DOUBLE, safe_rank(mesh->bottom_id), 19,
			MPI_COMM_WORLD, &status);
		if (mesh->bottom_id != -1)
			for (x = 0; x < v_inner; x++)
				for (k = 0; k < DIRECTIONS; k++)
					m->planes[k][(x+1)*H + (H-1)] = mesh->buffer[x*DIRECTIONS+k];
	}

	//--- Diagonal: pack 9 values per corner ---
	{
		double send_corner[DIRECTIONS], recv_corner[DIRECTIONS];

		//top-left
		for(k=0;k<DIRECTIONS;k++) send_corner[k] = m->planes[k][1*H+1];
		MPI_Sendrecv(send_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_TOP_LEFT]), 20,
			recv_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_BOTTOM_RIGHT]), 20,
			MPI_COMM_WORLD, &status);
		if(mesh->corner_id[CORNER_BOTTOM_RIGHT]!=-1)
			for(k=0;k<DIRECTIONS;k++) m->planes[k][(mesh->width-1)*H+(H-1)] = recv_corner[k];

		//bottom-left
		for(k=0;k<DIRECTIONS;k++) send_corner[k] = m->planes[k][1*H+(H-2)];
		MPI_Sendrecv(send_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_BOTTOM_LEFT]), 21,
			recv_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_TOP_RIGHT]), 21,
			MPI_COMM_WORLD, &status);
		if(mesh->corner_id[CORNER_TOP_RIGHT]!=-1)
			for(k=0;k<DIRECTIONS;k++) m->planes[k][(mesh->width-1)*H+0] = recv_corner[k];

		//top-right
		for(k=0;k<DIRECTIONS;k++) send_corner[k] = m->planes[k][(mesh->width-2)*H+1];
		MPI_Sendrecv(send_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_TOP_RIGHT]), 22,
			recv_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_BOTTOM_LEFT]), 22,
			MPI_COMM_WORLD, &status);
		if(mesh->corner_id[CORNER_BOTTOM_LEFT]!=-1)
			for(k=0;k<DIRECTIONS;k++) m->planes[k][0*H+(H-1)] = recv_corner[k];

		//bottom-right
		for(k=0;k<DIRECTIONS;k++) send_corner[k] = m->planes[k][(mesh->width-2)*H+(H-2)];
		MPI_Sendrecv(send_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_BOTTOM_RIGHT]), 23,
			recv_corner, DIRECTIONS, MPI_DOUBLE, safe_rank(mesh->corner_id[CORNER_TOP_LEFT]), 23,
			MPI_COMM_WORLD, &status);
		if(mesh->corner_id[CORNER_TOP_LEFT]!=-1)
			for(k=0;k<DIRECTIONS;k++) m->planes[k][0*H+0] = recv_corner[k];
	}
}

/*******************  FUNCTION  *********************/
void save_frame_all_domain( FILE * fp, Mesh *source_mesh, Mesh *temp )
{
	int i = 0;
	int comm_size, rank;
	MPI_Status status;
	int total = Mesh_total_doubles(source_mesh);

	MPI_Comm_size( MPI_COMM_WORLD, &comm_size );
	MPI_Comm_rank( MPI_COMM_WORLD, &rank );

	if( 1 < comm_size )
	{
		if( rank == 0 )
		{
			save_frame(fp,source_mesh);
			for( i = 1 ; i < comm_size ; i++ )
			{
				MPI_Recv( temp->block, total, MPI_DOUBLE, i, 0, MPI_COMM_WORLD, &status );
				save_frame(fp,temp);
			}
		} else {
			MPI_Send( source_mesh->block, total, MPI_DOUBLE, 0, 0, MPI_COMM_WORLD );
		}
	} else {
		save_frame(fp,source_mesh);
	}
}
