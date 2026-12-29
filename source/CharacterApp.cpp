#include "CharacterApp.h"
#include "ParticlePlugin.h"
#include "ScenePlugin.h"
#include "FlagSet.h"
#include "WorldPlugin.h"

CharacterApp::CharacterApp() {}

// Called when switching into this state before the first time run is called
void CharacterApp::enter(std::shared_ptr<MachineState> from) {
	VulkanPlugin* window = getTool<VulkanPlugin>();
	ScenePlugin* scene = getTool<ScenePlugin>();
	ParticlePlugin* particles = getTool<ParticlePlugin>();

	//Load the model
	//scene->createModelSet(Ball::BALL_MODEL, Ball::BALL_MODEL, true);

	// Make a particle for the mouse
	mouse_particle_id = particles->createParticle(0);
	particles->setColor(mouse_particle_id, glm::vec4(1, 0, 0, 1));
	glm::mat4 particle_pose = glm::mat4(1.0f);
	particles->setPose(mouse_particle_id, particle_pose);

	// Set up a light for the scene
	ScenePlugin::LightComponent lc;
	glm::vec3 light_position = glm::vec3(45, 45, -5);
	glm::vec3 look_at = glm::vec3(0, 0, 0);
	lc.light_color = glm::vec4(0.5, 0.5, 0.5, 1);
	light_id = scene->createLight<ScenePlugin::ScreenPushConstants, ScenePlugin::LightComponent>(light_position, look_at, glm::vec3(0, 1, 0), 0.55f, 30, 2048, 0, lc);

	// Place the camera
	glm::vec3 camera_position = { 0,20,-3 };
	float fov = 0.7f;
	window->window_target->setCamera(camera_position, look_at, fov, glm::vec3(0, 1, 0));



	std::shared_ptr<GLTF> box = std::make_shared<GLTF>();
	box->setBoundingBoxModel(min, max, glm::vec4(0.5f, 0.5f, 0.8f, 1));
	box = box->createMirrorImage(); // Flips winding order inside out
	scene->createModelSet("room", box);
	room_instance_id = scene->createInstance("room", glm::mat4(1.0f));

	for (int k = 0; k < 5; k++) {
		display_particles.push_back(particles->createParticle(0));
	}

	float scale = 1.0f ;
	scene->createModelSet(MODEL, MODEL, false);
	for (auto& anim_file : ANIMATIONS) {
		scene->addAnimation(anim_file, anim_file, 0);
	}
	
	/*
	model_id = scene->createInstance(MODEL, glm::translate(glm::vec3(0, -1, 0)));
	scene->enableVRMSpringBones(model_id);
	scene->animateInstance(model_id, ANIMATIONS[BACK],true,0,1.0f) ;
	scene->animateInstance(model_id, ANIMATIONS[LEFT_WALK], true,0, 0.93333f);
	scene->overrideBoneTranslation(model_id,1,glm::vec3(0,1.9,0)) ;
	*/

	
	int look_bone = 1 ; // TODO figure out head look bone
	character_view = std::make_shared<CharacterAnimationSet>(MODEL,1.0f,1,look_bone,ANIMATIONS,TRIANGLES) ;
	character_scene_id = scene->createInstance(MODEL, glm::mat4(1.0f));
	scene->enableVRMSpringBones(character_scene_id,15.0,3.0f);

	for(int k=0; k <TURN_RATE.size();k++){
		character_view->setMaxTurnRate(ANIMATIONS[k], TURN_RATE[k]) ;
	}
	
}

//Called every frame while the state is active
void CharacterApp::run() {
	VulkanPlugin* window = getTool<VulkanPlugin>();
	ScenePlugin* scene = getTool<ScenePlugin>();
	ParticlePlugin* particles = getTool<ParticlePlugin>();

	// Get the current time and time slice of the frame
	current_time = now();
	float dt = microsBetween(last_run_time, current_time) / 1000000.0f;
	if (dt < 0 || dt > 0.5f) {
		dt = 0; // don't move on frames where something is amiss with the clock
	}
	time += dt;
	last_run_time = current_time;

	// get the 3D ray from the mouse position on the screen
	glm::vec3 ray_origin = window->window_target->camera_position;
	glm::vec3 ray_direction = window->getMouseRay();

	float t = 1.0f; 
	//Place the mouse particle
	glm::vec3 mouse_position;
	if (t > 0) { // collision
		particles->setColor(mouse_particle_id, glm::vec4(0, 0, 1, 1)); // blue
		mouse_position = window->window_target->camera_position + window->getMouseRay() * t; // hit postion
	}
	else { // no collision
		particles->setColor(mouse_particle_id, glm::vec4(1, 0, 0, 1)); // red
		mouse_position = window->window_target->camera_position + window->getMouseRay() * 3.0f; // arbitrary depth on no collision
	}
	glm::mat4 particle_pose = glm::mat4(1.0f);
	particle_pose = glm::translate(particle_pose, mouse_position);
	particle_pose = glm::scale(particle_pose, glm::vec3(particle_size, particle_size, particle_size));
	particles->setPose(mouse_particle_id, particle_pose);



	

	// Check if escape pressed to exit
	if (window->getLastKeyPress() == SDLK_ESCAPE) {
		getTool<FlagSet>()->setInt(AsyncPlugin::SHUTDOWN_FLAG, 1);
	}
	

	Uint32 which_pad = window->getLastGamepadPress().first; // select the gamepad that most recently pressed a button
	glm::vec2 left_stick, right_stick ;
	left_stick.x = 1.0f * window->getGamepadAxis(which_pad, SDL_GAMEPAD_AXIS_LEFTX);
	left_stick.y = 1.0f * window->getGamepadAxis(which_pad, SDL_GAMEPAD_AXIS_LEFTY);// game uses Vulkan coordinates which are flipped
	right_stick.x = 1.0f * window->getGamepadAxis(which_pad, SDL_GAMEPAD_AXIS_RIGHTX);
	right_stick.y = 1.0f * window->getGamepadAxis(which_pad, SDL_GAMEPAD_AXIS_RIGHTY);
	

	
	//is facing not applied, then follow movement
	if(glm::length(right_stick) < 0.2f && glm::length(left_stick) > 0.2f){
		right_stick = left_stick ;
	}

	float target_facing_angle = facing_angle ;
	if(glm::length(right_stick) > 0.2f){ // dead zone
		target_facing_angle = atan2f(right_stick.x, right_stick.y); // this is not a bug, it needs to be rotated and fipped and just coincidentally looks like a bug
		//Adjust to be within half circle
		while (facing_angle - target_facing_angle > 3.1415926f) {
			facing_angle -= 2.0f * 3.1415926f;
		}
		while (facing_angle - target_facing_angle < -3.1415926f) {
			facing_angle += 2.0f * 3.1415926f;
		}
	}
	

	if(character_state == MOVING_STATE){
		bool running = window->getGamepadButton(which_pad, SDL_GAMEPAD_BUTTON_A) ;
		glm::vec3 target_velocity = glm::vec3(left_stick.x, 0, left_stick.y) * (running ? run_speed : walk_speed);

		
		
		if(glm::distance(target_velocity,velocity) < acceleration*dt){
			velocity = target_velocity ;
		}else{
			glm::vec3 dv = glm::normalize(target_velocity - velocity) * acceleration * dt;
			velocity += dv ;
		}
		position += velocity * dt;

		float da = dt * move_turn_speed;
		if (fabs(facing_angle - target_facing_angle) < da) {
			facing_angle = target_facing_angle;
		}
		else if (facing_angle < target_facing_angle) {
			facing_angle += da;
		}
		else {
			facing_angle -= da;
		}

		if(glm::length(velocity) < 0.1f){
			velocity = glm::vec3(0,0,0) ;
			character_state = IDLE_STATE ;
			//printf("IDLE 1\n");
		}
	}else if(character_state == IDLE_STATE){
		move_speed = walk_speed*0.5f;
		if (glm::length(left_stick) > 0.2f) {
			character_state = MOVING_STATE ;
			//printf("Moving 1\n");
		}else{
			if(target_facing_angle - facing_angle > required_turn_angle){
				character_state = TURNING_STATE ;
				turning_animation = LEFT_TURN ;
				turning_phase = 0 ;
				character_view->addOverride(1, turning_animation);
				//printf("TURNING 1\n");
			}else if(target_facing_angle - facing_angle < -required_turn_angle){
				character_state = TURNING_STATE;
				turning_animation = RIGHT_TURN;
				turning_phase = 0;
				character_view->addOverride(1,turning_animation) ;
				//printf("TURNING 2\n");
			}
		}
	}else if(character_state == TURNING_STATE) {
		
		turning_phase += dt* stationary_turn_speed / character_view->blend_animations[turning_animation].duration ;
		//printf("turning phase: %f\n", turning_phase) ;
		character_view->setOverridePhase(1, turning_animation,turning_phase) ;

		float turning_weight = 1.0f ;
		
		character_view->setOverrideWeight(1, turning_animation, turning_weight);
		

		if(turning_phase >= 1.0f){
			position += character_view->getRelativeRootMovement(turning_animation) ;
			facing_angle += character_view->blend_animations[turning_animation].look_turn ;
			
			turning_phase = 0 ;
			character_state = IDLE_STATE;
			character_view->removeOverride(1,turning_animation) ;
			//printf("IDLE 2\n");
			glm::vec3 facing = glm::vec3(sinf(facing_angle), 0, cosf(facing_angle));
			character_view->reset(position, facing, glm::vec3(0, 0, 0));

			character_view->blend_animations[IDLE].weight = 1 ;
		}	
			

	}

	glm::vec3 facing = glm::vec3(sinf(facing_angle),0,cosf(facing_angle)) ;
	character_view->update(dt,position,facing,velocity) ;
	std::pair<glm::mat4, std::vector<GLTF::Node>> character_pose = character_view->getScenePose();
	scene->setPose(character_scene_id, character_pose.first, character_pose.second);


	//look_at = position ;

	

	updateCamera();
	updatePanel();
}

// Called when switching out of this state after the last time run is called
void CharacterApp::exit(std::shared_ptr<MachineState> to) {
	ScenePlugin* scene = getTool<ScenePlugin>();
	ParticlePlugin* particles = getTool<ParticlePlugin>();
	particles->destroyParticle(mouse_particle_id);
}

void CharacterApp::updateCamera() {
	VulkanPlugin* window = getTool<VulkanPlugin>();
	ScenePlugin* scene = getTool<ScenePlugin>();
	if (window->mouseDown(3)) { // right mouse button
		if (!mouse_down_right) {
			mouse_down_position_right = window->getMousePosition();
			camera_down_thi = camera_thi;
			camera_down_theta = camera_theta;
		}
		glm::vec2 mouse_position = window->getMousePosition();
		mouse_down_right = true;
		camera_theta = camera_down_theta + camera_x_speed * (mouse_position.x - mouse_down_position_right.x);
		camera_thi = camera_down_thi + camera_y_speed * (mouse_position.y - mouse_down_position_right.y);
		camera_thi = fmax(fmin(camera_thi, 3.14159f * 0.5f), - 3.14159f * 0.5f);
		mouse_down_position_right = window->getMousePosition();
		camera_down_thi = camera_thi;
		camera_down_theta = camera_theta;

	}
	else {
		mouse_down_right = false;
	}

	if (mouse_wheel_y_previous < window->getMouseWheelPosition().y) {
		zoom *= 0.95f;
	}
	else if (mouse_wheel_y_previous > window->getMouseWheelPosition().y) {
		zoom /= 0.95f;
	}

	if (zoom < 0.05f) {
		zoom = 0.05f;
	}
	mouse_wheel_y_previous = window->getMouseWheelPosition().y;

	glm::vec3 camera_position = glm::vec3(cosf(camera_theta) * cosf(camera_thi), sinf(camera_thi), sinf(camera_theta) * cosf(camera_thi)) * zoom;
	window->window_target->setCamera(camera_position, look_at, fov, glm::vec3(0, 1, 0));

	glm::vec3 light_position = glm::vec3(cosf(light_theta) * cosf(light_thi), sinf(light_thi), sinf(light_theta) * cosf(light_thi)) * light_zoom;

	scene->moveLight<ScenePlugin::ScreenPushConstants, ScenePlugin::LightComponent>(light_id, light_position, light_look_at, glm::vec3(0, 1, 0), light_fov, 30);
}


void CharacterApp::updatePanel() {
	PanelPlugin* panels = getTool<PanelPlugin>();
	VulkanPlugin* window = getTool<VulkanPlugin>();
	WorldPlugin* worlds = getTool<WorldPlugin>();

	//int panel_width = 370;
	//int panel_height = 65;

	int panel_width = 800;
	int panel_height = 300;

	if (!debug_panel_enabled) {
		if (debug_panel != -1) {
			debug_label.reset();
			panels->deletePanel(debug_panel);
			debug_panel = -1;
		}
		return;
	}

	if (debug_panel == -1) {
		debug_panel = panels->createPanel(panel_width, panel_height, { 0.4,0.4,0.6,0.7 });
		debug_label = std::shared_ptr<PanelPlugin::Label>(new PanelPlugin::Label(debug_panel, "Debug Info", panel_width * 0.5f, 10, true, "arial"));
		debug_label->setColors(glm::vec4(0), glm::vec4(0), glm::vec4(0, 0, 0, 1), glm::vec4(0), 0, glm::vec4(1, 1, 1, 1), 4);

	}
	else {
		total_dt += worlds->getTimeStep();
		debug_frames++;
		if (total_dt > 1.0) {
			debug_fps = (int)(debug_frames / total_dt);
			debug_frames = 0;
			total_dt = 0;
			debug_ping = (int)(1000 * worlds->getPing());

		}

		std::string d = concat(" fps:", debug_fps);
		d += concat("\n ping:", debug_ping);
		//d += " \n " + info_string;
		//d += (char)('a' + randomFloat()*25) ;
		//d = " " ;
		//printf("%s\n", d.c_str());
		//d = concat(d +" \n observations:", worlds->observationSize() );
		debug_label->setText(d, panel_width);
	}

	float screen_x = window->window_target->width / 5.0f;
	float screen_y = window->window_target->height / 10.0f;

	float debug_depth = 0.5f;
	float size = panel_height * 0.5f;

	glm::vec3 Z = window->getPixelRay(screen_x, screen_y) * debug_depth;
	glm::vec3 X = window->getPixelRay(screen_x + size * panel_width / panel_height, screen_y) * debug_depth - Z;
	glm::vec3 Y = window->getPixelRay(screen_x, screen_y - size) * debug_depth - Z;
	X -= glm::dot(X, Z) * Z;
	Y -= glm::dot(Y, Z) * Z;

	glm::vec3 origin = window->window_target->camera_position + Z - X * 0.5f - Y * 0.5f;
	PanelPlugin::DefaultInstance inst = panels->getPanelInstance<PanelPlugin::DefaultInstance>(debug_panel);
	inst.pose = panels->getPose(origin, X, Y);


	panels->setPanelInstance(debug_panel, inst);
	//printf("o:%f,%f,%f  x:%f,%f,%f  Y:%f,%f,%f \n", origin.x, origin.y, origin.z, X.x,X.y,X.z,Y.x,Y.y,Y.z) ;



}
