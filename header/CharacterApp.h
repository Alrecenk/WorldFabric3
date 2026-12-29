#ifndef _CHARACTER_APP_H_
#define _CHARACTER_APP_H_ 1

#include "AsyncPlugin.h"
#include "MachineState.h"
#include "Registry.h"
#include "Physics.h"
#include "PanelPlugin.h"
#include "CharacterAnimationSet.h"

class CharacterApp : public MachineState {

public:


	static inline const std::string state_name = "character_state";

	CharacterApp();

	//Called every frame while the state is active
	void run() override;

	// Called when switching into this state before the first time run is called
	void enter(std::shared_ptr<MachineState> from) override;

	// Called when switching out of this state after the last time run is called
	void exit(std::shared_ptr<MachineState> to) override;

	void updateCamera();

	void updatePanel();

	int debug_panel = -1;
	std::shared_ptr<PanelPlugin::Label> debug_label;
	int debug_frames = 0;
	float total_dt = 0;
	int debug_fps = 0;
	int debug_ping = 0;
	bool debug_panel_enabled = true;
	
	int character_scene_id = -1 ;

	
	std::shared_ptr<CharacterAnimationSet> character_view;
	glm::vec3 position = glm::vec3(0, 0.0f, 2.0f);
	glm::vec3 velocity = glm::vec3(0, 0.0f, 0.0f);
	float facing_angle = 0;

	static inline const int IDLE_STATE = 0 ;
	static inline const int TURNING_STATE = 1;
	static inline const int MOVING_STATE = 2;
	static inline const float required_turn_angle = 1.2f ; // angle mismatch required to play idle turn animation
	int turning_animation = 0 ;
	float turning_phase = 0 ;
	int character_state = IDLE_STATE ;


	float stationary_turn_speed = 1.3f;
	float walk_speed = 1.5f;
	float run_speed = 3.5f;
	float move_speed = walk_speed ;
	float move_turn_speed = 5.5f ;
	float acceleration = 15.0f ;


private:

	static inline std::string MODEL = "./assets/ArchiveGirl.vrm";
	int model_id = -1;
	static inline std::vector<std::string> ANIMATIONS = {
		"./assets/animations/walking_backwards.vrma",
		"./assets/animations/walking.vrma",
		"./assets/animations/running.vrma",
		"./assets/animations/left_strafe_walk.vrma",
		"./assets/animations/left_strafe.vrma",
		"./assets/animations/right_strafe_walk.vrma",
		"./assets/animations/right_strafe.vrma",
		"./assets/animations/idle.vrma",
		"./assets/animations/left_turn.vrma",
		"./assets/animations/right_turn.vrma"
	} ;

	static inline std::vector<float> TURN_RATE = {
		3.5f,
		3.5f,
		5.5f,
		3.5f,
		5.5f,
		3.5f,
		5.5f,
		0.0f,
		0.0f,
		0.0f
	} ;
	static inline int BACK = 0 ;
	static inline int WALK = 1;
	static inline int RUN = 2;
	static inline int LEFT_WALK = 3; 
	static inline int LEFT = 4;
	static inline int RIGHT_WALK = 5;
	static inline int RIGHT = 6;
	static inline int IDLE = 7;
	static inline int LEFT_TURN = 8;
	static inline int RIGHT_TURN = 9;


	static inline std::vector<glm::ivec3> TRIANGLES = {
		{ LEFT,LEFT_WALK,BACK },{ RIGHT,RIGHT_WALK,BACK },
		{IDLE,WALK,LEFT_WALK},{ IDLE,WALK,RIGHT_WALK },{ IDLE,BACK,LEFT_WALK },{ IDLE,BACK,RIGHT_WALK },
		{WALK,RUN,RIGHT_WALK},{ WALK,RUN,LEFT_WALK }, {RUN,LEFT_WALK, LEFT},{ RUN,RIGHT_WALK, RIGHT },
		
	} ;

	static inline std::vector<int> TURN_ANIMATIONS = {
		LEFT_TURN,RIGHT_TURN
	};
	
	
	
	std::vector<int> scene_ids;
	double time = 0;

	float particle_size = 0.005f;
	int light_id = -1; // Scene light
	int mouse_particle_id = -1;
	std::chrono::high_resolution_clock::time_point last_run_time;
	std::chrono::high_resolution_clock::time_point current_time;

	glm::vec3 min = { -4,0,-4 };
	glm::vec3 max = { 4,4,4 };
	int room_instance_id = -1;

	std::vector<int> display_particles;

	// Camera control stuff
	glm::vec3 look_at = glm::vec3(0, 0.0f, 0);
	glm::vec3 light_look_at = glm::vec3(0, 0, 0);
	float fov = 1.0f;
	float camera_theta = 3.1415926f *0.5f;
	float camera_thi = 0.5f;
	bool mouse_down_left = false;
	glm::vec2 mouse_down_position_left;
	bool mouse_down_right = false;
	glm::vec2 mouse_down_position_right;
	float camera_down_theta = 0.0f;
	float camera_down_thi = 0.0f;
	float camera_x_speed = 0.002f;
	float camera_y_speed = 0.002f;
	float zoom = 6.0f;
	float light_zoom = 12.0f;
	float light_fov = 1.0f;
	float light_theta = 0.4f;
	float light_thi = 1.2f;
	float mouse_wheel_y_previous = 0.0f;

};

#endif // #ifndef _CHARACTER_APP_H_