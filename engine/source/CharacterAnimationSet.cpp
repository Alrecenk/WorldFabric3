#include "CharacterAnimationSet.h"

#include "Utilities.h"

#include "glm/gtx/common.hpp"
#include "glm/gtx/norm.hpp" // for distance2
#include "glm/gtx/quaternion.hpp" // for glm::rotation


//Initialize acharacter animatr using modelsand animations already loaded into the ScenePlugin
CharacterAnimationSet::CharacterAnimationSet(const std::string& character_model, float scale, int root_bone, int look_bone,
	const std::vector<std::string>& animations,const std::vector<glm::ivec3>& triangles){
	ScenePlugin* scene = getTool<ScenePlugin>();
	model_name = character_model ;
	model = scene->getModelController(model_name) ;
	model_scale = scale;
	model_root_bone = root_bone ;
	model_look_bone = look_bone ;
	int k = 0 ;
	for(const std::string& anim_name : animations){
		Animation animation ;
		animation.name = anim_name ;
		animation.gltf = scene->getAnimationController(anim_name) ;
		animation.gltf_index = scene->getAnimationControllerIndex(anim_name) ;
		animation.duration = animation.gltf->animations[animation.gltf_index].duration ;

		//If this animaton does not match the node number, then build a bone mapping
		if (model->nodes.size() != animation.gltf->nodes.size()) {
			int anim_index = 0;
			int model_index = 0;
			for (GLTF::Node& anim_node : animation.gltf->nodes) {
				model_index = 0;
				bool found = false;
				//For VRMA human animations the animation bones match the human bone names
				if (model->human_bone.find(anim_node.name) != model->human_bone.end()) {
					animation.bone_map[anim_index] = model->human_bone[anim_node.name];
					found = true;
					if(animation.bone_map[anim_index] == model_root_bone){
						animation.root_bone = anim_index ;
					}
					if (animation.bone_map[anim_index] == model_look_bone) {
						animation.look_bone = anim_index;
					}
				} else { // failing that try looking for identically named bones in the node names
					for (GLTF::Node& model_node : model->nodes) {
						if (anim_node.name == model_node.name) {
							animation.bone_map[anim_index] = model_index;
							found = true;
							if (animation.bone_map[anim_index] == model_root_bone) {
								animation.root_bone = anim_index;
							}
							if (animation.bone_map[anim_index] == model_look_bone) {
								animation.look_bone = anim_index;
							}
						}
						model_index++;
					}
				}
				if (!found) {
					//printf("Cannot map animation bone data for %s when applying %s animation to a model.\n", anim_node.name.c_str(), anim_name.c_str());
				}
				anim_index++;
			}
		}else{
			animation.root_bone = model_root_bone ; // no bone map so same root bone
		}

		std::vector<GLTF::Node> start_pose = animation.gltf->getPose(animation.gltf_index, 0);
		std::vector<GLTF::Node> end_pose = animation.gltf->getPose(animation.gltf_index, animation.duration);
		animation.root_zero = start_pose[animation.root_bone].translation ;
		animation.root_translation = end_pose[animation.root_bone].translation - animation.root_zero;
		animation.relative_velocity.x = animation.root_translation.x / animation.duration ;
		animation.relative_velocity.y = animation.root_translation.z / animation.duration ;
		if(animation.gltf->is_VRMA){
			animation.relative_velocity *= animation.gltf->VRMA_translation_scale ;
			animation.root_translation *= animation.gltf->VRMA_translation_scale;
			animation.root_zero *= animation.gltf->VRMA_translation_scale;
		
		}
		animation.max_angular_speed = 0.0f;
		animation.look_turn = glm::eulerAngles(end_pose[animation.look_bone].rotation).y ;
		/*
		printf("%s : Duration: %f, V: %f, %f  Turn: %f\n", animation.name.c_str(), animation.duration, animation.relative_velocity.x, animation.relative_velocity.y, animation.look_turn) ;
		printf("  Start: %f,%f,%f \n", start_pose[animation.root_bone].translation.x, start_pose[animation.root_bone].translation.y, start_pose[animation.root_bone].translation.z) ;
		printf("  End: %f,%f,%f \n", end_pose[animation.root_bone].translation.x, end_pose[animation.root_bone].translation.y, end_pose[animation.root_bone].translation.z);
		printf("  Move: %f,%f,%f \n", animation.root_translation.x, animation.root_translation.y, animation.root_translation.z);
		*/
		k++;
		blend_animations.push_back(animation) ;
	}
	blend_triangles = triangles ;
	//compute border
	std::unordered_set<glm::ivec2> edge_set;
	for(glm::ivec3& t : blend_triangles){
		glm::ivec2 edges[3] = {glm::ivec2(t.x,t.y),glm::ivec2(t.y,t.z),glm::ivec2(t.z,t.x)} ;
		for(glm::ivec2& e : edges){
			if(e.x > e.y){
				int z = e.x ;
				e.x = e.y ;
				e.y = z ;
			}
			if(edge_set.find(e) != edge_set.end()){
				edge_set.erase(e);
			}else{
				edge_set.insert(e);
			}
		}
	}
	for(const glm::ivec2& e : edge_set){
		blend_border.push_back(e);
	}
}

//Teleport character and force their current facing and velocity direction
void CharacterAnimationSet::reset(const glm::vec3& p, const glm::vec3& f, const glm::vec3& v){
	position = p ;
	logical_facing = f ;
	visual_facing = f ;
	root_facing = glm::vec2(f.x, f.z) ;
	velocity = v ;
	phase = 0 ;
	for(Animation& animation : blend_animations){
		animation.weight = 0 ;
	}
}

//Sets the allowed root turning during an animation
void CharacterAnimationSet::setMaxTurnRate(const std::string& anim_name, float turn_rate){
	for (auto& animation : blend_animations) {
		if(animation.name == anim_name){
			animation.max_angular_speed = turn_rate ;
		}
	}
}

//Returns data for use with ScenePlugin::setPose
std::pair<glm::mat4, std::vector<GLTF::Node>> CharacterAnimationSet::getScenePose(){
	std::vector<std::pair<std::vector<GLTF::Node>, float>> poses;
	poses.push_back(std::pair<std::vector<GLTF::Node>, float>(model->original_pose, 0.0f)); // add original base pose as root pose of weight 0 for consistency across frames
	int k = 0 ;
	for (auto& animation : blend_animations) {
		if (animation.weight > 0) {
			//printf("%f : %f \n",phase, animation.duration) ;
			auto pose = animation.gltf->getPose(animation.gltf_index, phase * animation.duration);
			if (pose.size() != poses[0].first.size()) { // if animation has different bone indices
				//create a blendable pose aligned with the primary model
				std::vector<GLTF::Node> mapped_pose;
				mapped_pose.reserve(poses[0].first.size());
				for (int k = 0; k < poses[0].first.size(); k++) {
					GLTF::Node n;
					n.animation_weight = 0.0f;
					mapped_pose.push_back(n);
				}
				//use the bone map to place the animation data onto the right bone indices in the model
				for (auto& [anim_bone, model_bone] : animation.bone_map) {
					mapped_pose[model_bone] = pose[anim_bone];
					if (animation.gltf->is_VRMA) { // VRMA are relative with special scaling that should be set on the animation
						mapped_pose[model_bone].translation = poses[0].first[model_bone].base_translation + animation.gltf->VRMA_translation_scale * mapped_pose[model_bone].translation;
					}
					auto& n = mapped_pose[model_bone] ;
				}

				mapped_pose[model_root_bone].translation -= animation.root_zero + animation.root_translation * phase ;

				poses.push_back(std::pair<std::vector<GLTF::Node>, float>(mapped_pose, animation.weight));
			}else {//animation and model have same bone count
				poses.push_back(std::pair<std::vector<GLTF::Node>, float>(pose, animation.weight));
			}
		}
		k++;
	}
	std::vector<GLTF::Node> final_pose = GLTF::blendPoseWeighted(poses);
	
	//APply the overrides on top of the motion pose
	for(auto& [ layer, override_animations] : overrides){
		std::vector<std::pair<std::vector<GLTF::Node>, float>> layer_poses;
		layer_poses.push_back(std::pair<std::vector<GLTF::Node>, float>(model->original_pose, 0.0f)); // add original base pose as root pose of weight 0
		float layer_weight = 0 ;
		for(auto& [animation_index, override] : override_animations){
			float weight = override.second ;
			if(weight > 0){
				layer_weight += weight ;
				Animation& animation = blend_animations[animation_index] ;
				float phase = override.first;
				//printf("player override for %s at phase : %f\n", animation.name.c_str(), phase) ;
				auto pose = animation.gltf->getPose(animation.gltf_index, phase * animation.duration);
				if (pose.size() != layer_poses[0].first.size()) { // if animation has different bone indices
					//create a blendable pose aligned with the primary model
					std::vector<GLTF::Node> mapped_pose;
					mapped_pose.reserve(layer_poses[0].first.size());
					for (int k = 0; k < layer_poses[0].first.size(); k++) {
						GLTF::Node n;
						n.animation_weight = 0.0f;
						mapped_pose.push_back(n);
					}
					//use the bone map to place the animation data onto the right bone indices in the model
					for (auto& [anim_bone, model_bone] : animation.bone_map) {
						mapped_pose[model_bone] = pose[anim_bone];
						if (animation.gltf->is_VRMA) { // VRMA are relative with special scaling that should be set on the animation
							mapped_pose[model_bone].translation = layer_poses[0].first[model_bone].base_translation + animation.gltf->VRMA_translation_scale * mapped_pose[model_bone].translation;
						}
						auto& n = mapped_pose[model_bone];
					}
					mapped_pose[model_root_bone].translation -= animation.root_zero ;
					layer_poses.push_back(std::pair<std::vector<GLTF::Node>, float>(mapped_pose, weight));
				}
				else {//animation and model have same bone count
					layer_poses.push_back(std::pair<std::vector<GLTF::Node>, float>(pose, weight));
				}
				
			}
		}

		//Overlay the layer onto the final pose
		if(layer_weight > 0){
			std::vector<std::pair<std::vector<GLTF::Node>, float>> poses ={{final_pose, 1.0f-layer_weight}} ;
			if(layer_poses.size() == 2){ // There was exactly one override in this layer
				//skip blending the layer and just overrides with the mapped pose
				poses.push_back(layer_poses[1]) ;
				//printf("only one in layer %d\n", layer);
			}else{
				auto layer_pose = GLTF::blendPoseWeighted(layer_poses);
				poses.push_back(std::pair<std::vector<GLTF::Node>, float>(layer_pose, layer_weight));
			}
			final_pose = GLTF::blendPoseWeighted(poses);
			//printf("layering override %d with weight %f\n", layer, layer_weight) ;
		}
	}

	//TODO head look IK

	//model->setPose(final_pose);
	//model->nodes[model_root_bone].translation = glm::vec3(0, 0, 0);
	glm::vec3 r = model->nodes[model_root_bone].translation + position ;
	//model->computeNodeMatrices();
	//auto bone_vector = model->getBoneVector();
	glm::mat4 transform = glm::mat4(1.0f);
	transform = glm::translate(transform, position);
	transform = glm::scale(transform, glm::vec3(model_scale, model_scale, model_scale));
	glm::quat rot = glm::rotation(glm::vec3(0, 0, 1), glm::vec3(root_facing.x, 0, root_facing.y));
	transform *= glm::mat4_cast(rot);

	return {transform, final_pose} ;
}

//Should be called every frame with the character's current game position, facing direction, and velocity
//Will update the animation and apply result to the scene
void CharacterAnimationSet::update(float dt, const glm::vec3& p, const glm::vec3& f, const glm::vec3& v){
	position = p;
	logical_facing = f ;
	velocity = v ;

	visual_facing = logical_facing; // TODO some smoothing or limiting

	float max_angular_speed = 0 ;
	for(auto& animation : blend_animations){
		max_angular_speed += animation.weight * animation.max_angular_speed ;
	}
	float target_facing_angle = atan2f(visual_facing.x, visual_facing.z); // this is not a bug, it needs to be rotated and fipped and just coincidentally looks like a bug
	float facing_angle = atan2f(root_facing.x, root_facing.y);
	float angle_error =  target_facing_angle - facing_angle ;
	//Adjust to be within half circle
	while (angle_error > 3.1415926f) {
		facing_angle += 2.0f * 3.1415926f;
		angle_error = target_facing_angle - facing_angle;
	}
	while (angle_error < -3.1415926f) {
		facing_angle -= 2.0f * 3.1415926f;
		angle_error = target_facing_angle - facing_angle;
	}
	// turn at the allowed rate of the currently playing animations
	float da = dt * max_angular_speed;
	if (fabs(angle_error) < da) {
		facing_angle = target_facing_angle;
	}
	else if (facing_angle < target_facing_angle) {
		facing_angle += da;
	} else {
		facing_angle -= da;
	}
	root_facing = glm::vec2(sinf(facing_angle), cosf(facing_angle));

	glm::vec2 Fx = glm::vec2(root_facing.y, -root_facing.x) ;
	glm::vec2 relative_velocity = glm::vec2(Fx.x * v.x + Fx.y * v.z, root_facing.x * v.x + root_facing.y * v.z) ;
	//First check inside the blend mesh
	std::vector<float> new_weights = std::vector<float>(blend_animations.size(),0.0f) ;
	bool found_triangle = false;
	for(const glm::ivec3& triangle : blend_triangles){
		std::pair<bool,glm::vec3> triangle_weights = getTriangleWeights(relative_velocity,triangle) ;
		if(triangle_weights.first){
			new_weights[triangle.x] = triangle_weights.second.x ;
			new_weights[triangle.y] = triangle_weights.second.y ;
			new_weights[triangle.z] = triangle_weights.second.z ;
			found_triangle = true ;
			break ;
		}
	}
	//If failed, then project onto border
	if(!found_triangle){
		float best_dist = FLT_MAX ;
		glm::ivec2 best_edge ;
		glm::vec2 best_weights ;
		bool found_edge = false;
		for(const glm::ivec2& edge : blend_border){
			std::pair<float, glm::vec2> edge_weights = getBorderWeights(relative_velocity,edge) ;
			if(edge_weights.first < best_dist){
				best_dist = edge_weights.first ;
				best_edge = edge ;
				best_weights = edge_weights.second ;
				found_edge = true ;
			}
		}
		if(found_edge){
			new_weights[best_edge.x] = best_weights.x;
			new_weights[best_edge.y] = best_weights.y;
		} else {
			printf("No viable character mapping for %f,%f!\n", relative_velocity.x, relative_velocity.y);
		}
	}
	
	//Enforce the maximum blend rate
	float dw = dt * weight_change_rate ; // max weight change this tick
	float total_weight = 0.0f ;
	for(int k=0;k<new_weights.size();k++){
		if(fabs(new_weights[k]-blend_animations[k].weight) > dw){
			if(new_weights[k] > blend_animations[k].weight){
				new_weights[k] = blend_animations[k].weight + dw ;
			}else{
				new_weights[k] = blend_animations[k].weight - dw;
			}
		}
		total_weight += new_weights[k] ;
	}
	
	//Normalize weights and compute target phase change rate
	float dpdt = 0 ;
	//printf("weights:\n");
	for (int k = 0; k < new_weights.size(); k++) {
		if(total_weight > 1e-4f){
			new_weights[k] /= total_weight ; // make sure weights add to 1
		}
		blend_animations[k].weight = new_weights[k];
		dpdt += new_weights[k] / blend_animations[k].duration ;
	}
	//calculate the true velocity and adjust speed (needed when some weights were a border)
	glm::vec2 anim_velocity ;
	for (int k = 0; k < new_weights.size(); k++) {
		anim_velocity += new_weights[k]* blend_animations[k].relative_velocity ;
	}
	float al = glm::length2(anim_velocity) ;
	if(al > 1e-4f){
		dpdt *= sqrtf(glm::length2(velocity) / al) ; // ignores direction but should be close enough
	}
	
	//printf("dpdt: %f  speed : %f anim_speed: %f \n", dpdt, glm::length(velocity), al) ;
	phase += dpdt * dt ;
	phase -= floorf(phase);			

}

//Returns the area of a 2D triangle (useful for barycentric coordinate calculations)
float CharacterAnimationSet::triangleArea(const glm::vec2& A, const glm::vec2& B, const glm::vec2& C) {
	return A.x * (B.y - C.y) + B.x * (C.y - A.y) + C.x * (A.y - B.y);
}

//Checks if a point is in a triangle and computes it's barycentric coordinates
//First return element is whether the given relative velocity is inside the given animation triangle
//If true, then the returned vector is the barycentric coordinates to be used as weights for the animations in that triangle
std::pair<bool, glm::vec3> CharacterAnimationSet::getTriangleWeights(const glm::vec2& rel_velocity, const glm::ivec3& tri){
	const glm::vec2& A = blend_animations[tri.x].relative_velocity;
	const glm::vec2& B = blend_animations[tri.y].relative_velocity;
	const glm::vec2& C = blend_animations[tri.z].relative_velocity;
	glm::vec3 weights ;
	//Get barycentric coordinates by area method
	float full_area = triangleArea(A,B,C);
	weights.x = triangleArea(rel_velocity,B,C)/full_area;
	weights.y = triangleArea(A, rel_velocity, C) / full_area;
	weights.z = 1.0f - weights.x - weights.y ;
	bool inside= weights.x >= -1e-4 && weights.y >= -1e-4 && weights.z >= -1e-4 ;
	return {inside, weights};
}

//projects a line toward the origin and intersects it with the border
//First return is the squared distance from the relative_velocity to the border segment (FLT_MAX if it does not intersect)
//If it intersects, second element is the weights for the border animations
std::pair<float, glm::vec2> CharacterAnimationSet::getBorderWeights(const glm::vec2& rel_velocity, const glm::ivec2& segment){
	const glm::vec2& A = blend_animations[segment.x].relative_velocity;
	const glm::vec2& B = blend_animations[segment.y].relative_velocity;
	const glm::vec2& P = rel_velocity ;
	glm::vec2 AB = B - A ;
	float det = P.x * AB.y - P.y * AB.x ;
	if(fabs(det) < 1e-3f){ // line is parallel to segment
		return {FLT_MAX, glm::vec2(0.0f)} ;
	}
	float t = (A.x * AB.y - A.y * AB.x) / det ; // X = rel_velocity * t
	float u = fabs(AB.x) > fabs(AB.y) ? (t * P.x - A.x) / AB.x : (t * P.y - A.y) / AB.y ; // X = A *(1-u) + B*u
	if(t>=0 && u>=0 && u <=1){
		glm::vec2 X = P * t ;
		float distance = glm::distance2(X,P) ;
		return {distance, glm::vec2(1.0f-u, u)} ;
	}else{
		return {FLT_MAX, glm::vec2(0)} ;
	}
}

//Adds an override animation 
void CharacterAnimationSet::addOverride(int layer, int animation){
	overrides[layer][animation] = {0,0} ;
}

//Removes an override animation
void CharacterAnimationSet::removeOverride(int layer, int animation){
	overrides[layer].erase(animation) ;
}

//Sets the weight on an override animation
void CharacterAnimationSet::setOverrideWeight(int layer, int animation, float weight){
	overrides[layer][animation].second = weight ;
}

//Sets the phase of an override animation
void CharacterAnimationSet::setOverridePhase(int layer, int animation, float phase){
	overrides[layer][animation].first = phase;
}

glm::vec3 CharacterAnimationSet::getRelativeRootMovement(int animation){
	glm::vec3 r = blend_animations[animation].root_translation ;
	glm::vec2 Fx = glm::vec2(root_facing.y, -root_facing.x);
	glm::vec3 relative_movement = glm::vec3(Fx.x * r.x + root_facing.x * r.z, r.y, Fx.y * r.x + root_facing.y * r.z);
	return relative_movement ;
}