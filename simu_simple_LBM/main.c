/********************  HEADERS  *********************/
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include "lbm_config.h"
#include "lbm_struct.h"
#include "lbm_phys.h"
#include "lbm_init.h"
#include "lbm_comm.h"

/*******************  FUNCTION  *********************/
void write_file_header(FILE * fp,lbm_comm_t * mesh_comm)
{
	lbm_file_header_t header;
	header.magick      = RESULT_MAGICK;
	header.mesh_height = MESH_HEIGHT;
	header.mesh_width  = MESH_WIDTH;
	header.lines       = mesh_comm->nb_y;
	fwrite(&header,sizeof(header),1,fp);
}

/*******************  FUNCTION  *********************/
FILE * open_output_file(lbm_comm_t * mesh_comm)
{
	FILE * fp;
	if (RESULT_FILENAME == NULL)
		return NULL;
	fp = fopen(RESULT_FILENAME,"w");
	if (fp == NULL) { perror(RESULT_FILENAME); abort(); }
	write_file_header(fp,mesh_comm);
	return fp;
}

void close_file(FILE* fp){
	MPI_Barrier(MPI_COMM_WORLD);
	fclose(fp);
}

/*******************  FUNCTION  *********************/
void save_frame(FILE * fp,const Mesh * mesh)
{
	lbm_file_entry_t buffer[WRITE_BUFFER_ENTRIES];
	int i,j,cnt;

	cnt = 0;
	for ( i = 1 ; i < mesh->width - 1 ; i++)
	{
		for ( j = 1 ; j < mesh->height - 1 ; j++)
		{
			double density = get_cell_density_soa(mesh, i, j);
			Vector v;
			get_cell_velocity_soa(v, mesh, i, j, density);
			double norm = sqrt(v[0]*v[0] + v[1]*v[1]);

			buffer[cnt].density = density;
			buffer[cnt].v = norm;
			cnt++;
			assert(cnt <= WRITE_BUFFER_ENTRIES);
			if (cnt == WRITE_BUFFER_ENTRIES)
			{
				fwrite(buffer,sizeof(lbm_file_entry_t),cnt,fp);
				cnt = 0;
			}
		}
	}
	if (cnt != 0)
		fwrite(buffer,sizeof(lbm_file_entry_t),cnt,fp);
}

/*******************  FUNCTION  *********************/
int main(int argc, char * argv[])
{
	Mesh mesh;
	Mesh temp;
	Mesh temp_render;
	lbm_mesh_type_t mesh_type;
	lbm_comm_t mesh_comm;
	int i, rank, comm_size;
	FILE * fp = NULL;
	const char * config_filename = NULL;

	MPI_Init( &argc, &argv );
	MPI_Comm_rank( MPI_COMM_WORLD, &rank );
	MPI_Comm_size( MPI_COMM_WORLD, &comm_size );

	if (argc >= 2) config_filename = argv[1];
	else config_filename = "config.txt";

	load_config(config_filename);
	if (rank == RANK_MASTER) print_config();

	lbm_comm_init( &mesh_comm, rank, comm_size, MESH_WIDTH, MESH_HEIGHT);
	Mesh_init( &mesh, lbm_comm_width( &mesh_comm ), lbm_comm_height( &mesh_comm ) );
	Mesh_init( &temp, lbm_comm_width( &mesh_comm ), lbm_comm_height( &mesh_comm ) );
	Mesh_init( &temp_render, lbm_comm_width( &mesh_comm ), lbm_comm_height( &mesh_comm ) );
	lbm_mesh_type_t_init( &mesh_type, lbm_comm_width( &mesh_comm ), lbm_comm_height( &mesh_comm ));

	if( rank == RANK_MASTER ) fp = open_output_file(&mesh_comm);

	setup_init_state( &mesh, &mesh_type, &mesh_comm);
	setup_init_state( &temp, &mesh_type, &mesh_comm);

	if (lbm_gbl_config.output_filename != NULL)
		save_frame_all_domain(fp, &mesh, &temp_render );

	MPI_Barrier(MPI_COMM_WORLD);

	//time steps -- fused stream-then-collide
	for ( i = 1 ; i < ITERATIONS ; i++ )
	{
		if( rank == RANK_MASTER && i % 100 == 0)
			printf("Progress [%5d / %5d]\n",i,ITERATIONS);

		special_cells( &mesh, &mesh_type, &mesh_comm);
		lbm_comm_ghost_exchange( &mesh_comm, &mesh );
		fused_collision_propagation( &temp, &mesh );

		//pointer swap
		{ double *t = mesh.block; mesh.block = temp.block; temp.block = t; }
		{ int k; for(k=0;k<DIRECTIONS;k++) { double *t=mesh.planes[k]; mesh.planes[k]=temp.planes[k]; temp.planes[k]=t; } }

		if ( i % WRITE_STEP_INTERVAL == 0 && lbm_gbl_config.output_filename != NULL )
			save_frame_all_domain(fp, &mesh, &temp_render );
	}

	if( rank == RANK_MASTER && fp != NULL) close_file(fp);

	lbm_comm_release( &mesh_comm );
	Mesh_release( &mesh );
	Mesh_release( &temp );
	Mesh_release( &temp_render );
	lbm_mesh_type_t_release( &mesh_type );

	MPI_Finalize();
	return EXIT_SUCCESS;
}
