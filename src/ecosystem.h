// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <vector>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>

// Forward declarations
class Server;
class Map; 
class MapBlock;
class MapNode;
class ContentFeatures;
class ServerActiveObject;

namespace Ecosystem {

// Constants for ecosystem simulation
constexpr float DEFAULT_TICK_RATE = 0.1f; // 10 ticks per second
constexpr int MAX_SPECIES = 100;
constexpr int MAX_ENTITIES_PER_SPECIES = 1000;

// Types of entities in the ecosystem
enum class EntityType {
	PLANT,
	ANIMAL,
	MONSTER,
	RESOURCE,
	SPECIAL
};

// Resource types
enum class ResourceType {
	WATER,
	FOOD,
	MINERAL,
	ENERGY,
	OXYGEN
};

// Entity state structure
struct EntityState {
	v3f position;
	float health;
	float energy;
	float age;
	float reproduction_timer;
	bool alive;
	std::unordered_map<ResourceType, float> resources;
	
	// For animals/monsters
	float hunger;
	float thirst;
	float fatigue;
	
	// For plants
	float growth_stage;
	bool mature;
	
	// For resources
	float amount;
	float regeneration_rate;
};

// Entity traits (genetic information)
struct EntityTraits {
	std::string species_name;
	EntityType type;
	float max_health;
	float max_energy;
	float metabolism_rate;
	float reproduction_rate;
	float lifespan;
	
	// For animals/monsters
	float movement_speed;
	float vision_range;
	float attack_strength;
	float defense_strength;
	
	// For plants
	float growth_rate;
	float water_requirement;
	float sunlight_requirement;
	
	// For resources
	float max_amount;
	float regeneration_rate;
};

// Interaction types between entities
enum class InteractionType {
	PREDATION,
	COMPETITION,
	SYMBIOSIS,
	MUTUALISM,
	COMMENSALISM,
	AMENSALISM
};

// Interaction rule between two species
struct InteractionRule {
	std::string species1;
	std::string species2;
	InteractionType type;
	float strength;
	float range;
};

// Environmental factors that affect the ecosystem
struct EnvironmentalFactors {
	float temperature;
	float humidity;
	float sunlight_intensity;
	float rainfall;
	float nutrient_level;
	float pollution_level;
};

// Ecosystem entity class
class Entity {
public:
	Entity(const std::string &species_name, const v3f &pos);
	~Entity() = default;
	
	// Update entity state
	void update(float dtime, const EnvironmentalFactors &env, const std::vector<std::shared_ptr<Entity>> &nearby_entities);
	
	// Interact with another entity
	void interact(const std::shared_ptr<Entity> &other, float distance);
	
	// Get entity state
	const EntityState &getState() const { return m_state; }
	
	// Get entity traits
	const EntityTraits &getTraits() const { return m_traits; }
	
	// Check if entity is alive
	bool isAlive() const { return m_state.alive; }
	
	// Get entity type
	EntityType getType() const { return m_traits.type; }
	
	// Get species name
	const std::string &getSpeciesName() const { return m_traits.species_name; }
	
	// Get position
	v3f getPosition() const { return m_state.position; }
	
	// Set position
	void setPosition(const v3f &pos) { m_state.position = pos; }
	
private:
	EntityState m_state;
	EntityTraits m_traits;
	
	// Private methods for entity behavior
	void updateHealth(float dtime);
	void updateEnergy(float dtime, const EnvironmentalFactors &env);
	void updateReproduction(float dtime);
	
	// Behavior methods based on entity type
	void plantBehavior(float dtime, const EnvironmentalFactors &env);
	void animalBehavior(float dtime, const EnvironmentalFactors &env, const std::vector<std::shared_ptr<Entity>> &nearby_entities);
	void monsterBehavior(float dtime, const EnvironmentalFactors &env, const std::vector<std::shared_ptr<Entity>> &nearby_entities);
	void resourceBehavior(float dtime, const EnvironmentalFactors &env);
};

// Ecosystem simulation class
class EcosystemSimulator {
public:
	EcosystemSimulator(Server *server, Map *map);
	~EcosystemSimulator() = default;
	
	// Initialize the ecosystem
	void initialize();
	
	// Update the ecosystem simulation
	void update(float dtime);
	
	// Add an entity to the ecosystem
	void addEntity(const std::shared_ptr<Entity> &entity);
	
	// Remove an entity from the ecosystem
	void removeEntity(const std::shared_ptr<Entity> &entity);
	
	// Get all entities in the ecosystem
	const std::vector<std::shared_ptr<Entity>> &getEntities() const { return m_entities; }
	
	// Get entities within a certain radius of a position
	std::vector<std::shared_ptr<Entity>> getEntitiesInRadius(const v3f &pos, float radius) const;
	
	// Get environmental factors at a position
	EnvironmentalFactors getEnvironmentalFactors(const v3f &pos) const;
	
	// Get interaction rules
	const std::vector<InteractionRule> &getInteractionRules() const { return m_interaction_rules; }
	
	// Add an interaction rule
	void addInteractionRule(const InteractionRule &rule);
	
	// Remove interaction rules for a species
	void removeInteractionRulesForSpecies(const std::string &species_name);
	
	// Get entity traits for a species
	const EntityTraits *getEntityTraits(const std::string &species_name) const;
	
	// Add entity traits for a new species
	void addEntityTraits(const EntityTraits &traits);
	
	// Update entity traits for a species
	void updateEntityTraits(const EntityTraits &traits);
	
	// Get current time in the ecosystem
	float getCurrentTime() const { return m_current_time; }
	
	// Set current time in the ecosystem
	void setCurrentTime(float time) { m_current_time = time; }
	
	// Get server pointer
	Server *getServer() const { return m_server; }
	
	// Get map pointer
	Map *getMap() const { return m_map; }
	
private:
	Server *m_server;
	Map *m_map;
	
	std::vector<std::shared_ptr<Entity>> m_entities;
	std::map<std::string, EntityTraits> m_entity_traits;
	std::vector<InteractionRule> m_interaction_rules;
	
	float m_current_time;
	float m_tick_accumulator;
	
	// Random number generator
	std::mt19937 m_rng;
	
	// Private methods
	void updateEnvironmentalFactors(float dtime);
	void updateEntityInteractions();
	void handleEntityReproduction(const std::shared_ptr<Entity> &parent);
	void cleanupDeadEntities();
	
	// Helper methods
	float getSunlightIntensity(const v3f &pos) const;
	float getTemperature(const v3f &pos) const;
	float getHumidity(const v3f &pos) const;
	float getNutrientLevel(const v3f &pos) const;
};

} // namespace Ecosystem