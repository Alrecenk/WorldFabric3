#ifndef _CHARACTER_ANIMATION_SET_H_
#define _CHARACTER_ANIMATION_SET_H_ 1

#include "ScenePlugin.h"

class CharacterAnimationSet {
public:
	class Animation{
	public:
		std::string name ; // key for ScenePlugin where the GLTF/VRMA of the animation
		std::shared_ptr<GLTF> gltf ; // direct reference to gltf in ScenePlugin for quick access
		int gltf_index  = 0 ; // index in GLTF of the naimation that this is (there can be more than one per file)
		int root_bone = -1 ; // root bone in the animation that matches the model root bone
		int look_bone = -1 ;
		glm::vec2 relative_velocity ; //(X,Z) velocity relative to root facing direction
		glm::vec3 root_translation ; //position of root node at end of animation
		glm::vec3 root_zero; //location of root at time zero
		float duration = 0.0f ; // length of animation cycle(animations should sync up with each other over their cycle)
		float weight = 0 ; // last blend, used for smoothing transitions
		float max_angular_speed = 0 ; // amount of root turning allowed by this animation
		float look_turn  ; // Angular change relative to facing over this animation
		 std::unordered_map<int, int> bone_map; // maps the bones on this animation GLTF to the bones of the model GLTF
	};

	std::vector<Animation> blend_animations; // Vertices of Blend Mesh
	std::vector<glm::ivec3> blend_triangles; // Triangles of blend mesh for in range blending
	std::vector<glm::ivec2> blend_border ; // Border segments of blend mesh for projecting for out of range blending

	std::string model_name ; // key in ScenePlugin for the GLTF/VRM of the displayed model
	float model_scale = 1.0f ; // scale of the character model
	int model_root_bone = -1 ;
	int model_look_bone = -1 ;
	std::shared_ptr<GLTF> model ;

	glm::vec3 position ; // last set game position
	glm::vec3 logical_facing ; //Direction character is facing in game logic
	glm::vec3 visual_facing ; // Direction character head is currently facing visually (lags behind)
	glm::vec2 root_facing ; //Direction model root is facing, (X,Z) no vertical
	float fix_k = 10.0f ; //Add position_error * -k * dt to velocity to move visual position toward true position (important for rollback)
	float max_position_error = 0.3f; //Visual position will jump to true if error exceeds this distance
	
	glm::vec3 velocity ; //last set game velocity
	float phase = 0 ; // current fraction of synced animation durations we are at
	float weight_change_rate = 20.0f ; // rate at which animation weights can change per second

	float max_head_turn = 1.0f ;//Maximum radians head can turn horizontally from root facing before a stationary turn animation is played
	float head_turn_speed = 1.5f ; // Speed at which head turns (radians/sec)

	std::map<int, std::map<int, std::pair<float, float>>> overrides ; // first key is layer, secnd key is animation, firat float is phase, second float is weight

	//Initialize acharacter animatr using modelsand animations already loaded into the ScenePlugin
	CharacterAnimationSet(const std::string& character_model, float scale, int root_bone, int look_bone,
		const std::vector<std::string>& animations, const std::vector<glm::ivec3>& triangles);

	//Teleport character and force their current facing and velocity direction
	void reset(const glm::vec3& p, const glm::vec3& f, const glm::vec3& v);

	//Sets the allowed root turning during an animation
	void setMaxTurnRate(const std::string& anim_name, float turn_rate);

	//Returns data for use with ScenePlugin::setPose
	std::pair<glm::mat4,std::vector<GLTF::Node>>  getScenePose();

	//Should be called every frame with the character's current game position, facing direction, and velocity
	//Will update the animation and apply result to the scene
	void update(float dt, const glm::vec3& p, const glm::vec3& f, const glm::vec3& v);

	//Returns the area of a 2D triangle (useful for barycentric coordinate calculations)
	static float triangleArea(const glm::vec2& A, const glm::vec2& B, const glm::vec2& C);

	//Checks if a point is in a triangle and computes it's barycentric coordinates
	//First return element is whether the given relative velocity is inside the given animation triangle
	//If true, then the returned vector is the barycentric coordinates to be used as weights for the animations in that triangle
	std::pair<bool,glm::vec3> getTriangleWeights(const glm::vec2& rel_velocity, const glm::ivec3& tri) ;

	//projects a line toward the origin and intersects it with the border
	//First return is the squared  distance from the relative_velocity to the border segment (FLT_MAX if it does not intersect)
	//If it intersects, second element is the weights for the border animations
	std::pair<float, glm::vec2> getBorderWeights(const glm::vec2& rel_velocity, const glm::ivec2& segment);

	//Adds an override animation 
	void addOverride(int layer, int animation) ;

	//Removes an override animation
	void removeOverride(int layer, int animation);

	//Sets the weight on an override animation
	void setOverrideWeight(int layer, int animation, float weight) ;

	//Sets the phase of an override animation
	void setOverridePhase(int layer, int animation, float phase);

	glm::vec3 getRelativeRootMovement(int animation) ;

};

#endif // #ifndef _CHARACTER_ANIMATION_SET_H_