// SPDX-License-Identifier: LGPL-2.1-or-later

#include "ecosystem.h"
#include "server.h"
#include "map.h"
#include "mapblock.h"
#include "content_mapnode.h"
#include "content_features.h"
#include "serveractiveobject.h"
#include "settings.h"
#include <cmath>
#include <algorithm>
#include <random>

namespace Ecosystem {

Entity::Entity(const std::string &species_name, const v3f &pos)
{
	m_traits = EntityTraits();
	m_traits.species_name = species_name;
	
	// Default traits based on species type
	if (species_name == "tree") {
		m_traits.type = EntityType::PLANT;
		m_traits.max_health = 100.0f;
		m_traits.max_energy = 50.0f;
		m_traits.metabolism_rate = 0.1f;
		m_traits.reproduction_rate = 0.01f;
		m_traits.lifespan = 1000.0f;
		m_traits.growth_rate = 0.5f;
		m_traits.water_requirement = 0.2f;
		m_traits.sunlight_requirement = 0.8f;
	} else if (species_name == "rabbit") {
		m_traits.type = EntityType::ANIMAL;
		m_traits.max_health = 50.0f;
		m_traits.max_energy = 30.0f;
		m_traits.metabolism_rate = 0.5f;
		m_traits.reproduction_rate = 0.1f;
		m_traits.lifespan = 200.0f;
		m_traits.movement_speed = 2.0f;
		m_traits.vision_range = 10.0f;
		m_traits.attack_strength = 1.0f;
		m_traits.defense_strength = 1.0f;
	} else if (species_name == "wolf") {
		m_traits.type = EntityType::MONSTER;
		m_traits.max_health = 80.0f;
		m_traits.max_energy = 40.0f;
		m_traits.metabolism_rate = 0.8f;
		m_traits.reproduction_rate = 0.05f;
		m_traits.lifespan = 300.0f;
		m_traits.movement_speed = 3.0f;
		m_traits.vision_range = 15.0f;
		m_traits.attack_strength = 5.0f;
		m_traits.defense_strength = 3.0f;
	} else if (species_name == "water") {
		m_traits.type = EntityType::RESOURCE;
		m_traits.max_health = 1000.0f;
		m_traits.max_energy = 0.0f;
		m_traits.metabolism_rate = 0.0f;
		m_traits.reproduction_rate = 0.0f;
		m_traits.lifespan = 0.0f;
		m_traits.max_amount = 1000.0f;
		m_traits.regeneration_rate = 0.5f;
	} else {
		// Default unknown species
		m_traits.type = EntityType::SPECIAL;
		m_traits.max_health = 100.0f;
		m_traits.max_energy = 50.0f;
		m_traits.metabolism_rate = 0.2f;
		m_traits.reproduction_rate = 0.05f;
		m_traits.lifespan = 100.0f;
	}
	
	// Initialize entity state
	m_state.position = pos;
	m_state.health = m_traits.max_health;
	m_state.energy = m_traits.max_energy * 0.5f;
	m_state.age = 0.0f;
	m_state.reproduction_timer = 0.0f;
	m_state.alive = true;
	
	// Initialize resource-specific state
	if (m_traits.type == EntityType::RESOURCE) {
		m_state.resources[ResourceType::WATER] = m_traits.max_amount * 0.8f;
		m_state.amount = m_traits.max_amount * 0.8f;
		m_state.regeneration_rate = m_traits.regeneration_rate;
	} else {
		m_state.resources[ResourceType::WATER] = 100.0f;
		m_state.resources[ResourceType::FOOD] = 100.0f;
		m_state.resources[ResourceType::ENERGY] = 100.0f;
	}
	
	// Initialize animal-specific state
	if (m_traits.type == EntityType::ANIMAL || m_traits.type == EntityType::MONSTER) {
		m_state.hunger = 0.0f;
		m_state.thirst = 0.0f;
		m_state.fatigue = 0.0f;
	}
	
	// Initialize plant-specific state
	if (m_traits.type == EntityType::PLANT) {
		m_state.growth_stage = 0.0f;
		m_state.mature = false;
	}
}

void Entity::update(float dtime, const EnvironmentalFactors &env, const std::vector<std::shared_ptr<Entity>> &nearby_entities)
{
	if (!m_state.alive) return;
	
	// Update age
	m_state.age += dtime;
	
	// Check if entity has reached lifespan
	if (m_traits.lifespan > 0.0f && m_state.age >= m_traits.lifespan) {
		m_state.alive = false;
		return;
	}
	
	// Update health and energy
	updateHealth(dtime);
	updateEnergy(dtime, env);
	
	// Update reproduction timer
	updateReproduction(dtime);
	
	// Update based on entity type
	switch (m_traits.type) {
	case EntityType::PLANT:
		plantBehavior(dtime, env);
		break;
	case EntityType::ANIMAL:
		animalBehavior(dtime, env, nearby_entities);
		break;
	case EntityType::MONSTER:
		monsterBehavior(dtime, env, nearby_entities);
		break;
	case EntityType::RESOURCE:
		resourceBehavior(dtime, env);
		break;
	default:
		break;
	}
}

void Entity::interact(const std::shared_ptr<Entity> &other, float distance)
{
	if (!m_state.alive || !other || !other->isAlive()) return;
	
	// TODO: Implement interaction logic based on species and distance
	std::string other_species = other->getSpeciesName();
	
	// Example: Predator-prey interaction
	if (m_traits.type == EntityType::MONSTER && other->getType() == EntityType::ANIMAL) {
		if (distance < 5.0f) {
			// Attack the prey
			other->m_state.health -= m_traits.attack_strength * 0.1f;
			m_state.energy += 5.0f;
		}
	} else if (m_traits.type == EntityType::ANIMAL && other->getType() == EntityType::PLANT) {
		if (distance < 2.0f) {
			// Eat the plant
			other->m_state.health -= 10.0f;
			m_state.energy += 10.0f;
			m_state.hunger = 0.0f;
		}
	} else if (m_traits.type == EntityType::PLANT && other->getType() == EntityType::RESOURCE) {
		if (distance < 3.0f && other_species == "water") {
			// Absorb water
			m_state.resources[ResourceType::WATER] = 100.0f;
		}
	}
}

void Entity::updateHealth(float dtime)
{
	// Health decreases over time based on damage and environmental factors
	// For simplicity, we'll just decrease health slightly over time
	m_state.health -= 0.01f * dtime;
	
	// Clamp health between 0 and max
	m_state.health = std::max(0.0f, std::min(m_state.health, m_traits.max_health));
	
	// Check if entity died
	if (m_state.health <= 0.0f) {
		m_state.alive = false;
	}
}

void Entity::updateEnergy(float dtime, const EnvironmentalFactors &env)
{
	// Energy decreases based on metabolism rate
	m_state.energy -= m_traits.metabolism_rate * dtime;
	
	// Energy increases based on environmental factors
	if (m_traits.type == EntityType::PLANT) {
		// Plants get energy from sunlight
		float sunlight_factor = env.sunlight_intensity / 100.0f;
		m_state.energy += m_traits.growth_rate * sunlight_factor * dtime;
	} else if (m_traits.type == EntityType::ANIMAL || m_traits.type == EntityType::MONSTER) {
		// Animals get energy from food
		float food_factor = m_state.resources[ResourceType::FOOD] / 100.0f;
		m_state.energy += m_traits.metabolism_rate * food_factor * dtime;
	}
	
	// Clamp energy between 0 and max
	m_state.energy = std::max(0.0f, std::min(m_state.energy, m_traits.max_energy));
}

void Entity::updateReproduction(float dtime)
{
	// Skip reproduction if entity is not mature or doesn't have enough energy
	if ((m_traits.type == EntityType::PLANT && !m_state.mature) || m_state.energy < m_traits.max_energy * 0.7f) {
		return;
	}
	
	// Update reproduction timer
	m_state.reproduction_timer += m_traits.reproduction_rate * dtime;
	
	// Check if ready to reproduce
	if (m_state.reproduction_timer >= 1.0f) {
		// Reset reproduction timer
		m_state.reproduction_timer = 0.0f;
		
		// Consume energy for reproduction
		m_state.energy -= m_traits.max_energy * 0.3f;
		
		// TODO: Implement actual reproduction logic
		// For now, we'll just log it
		infostream << "[Ecosystem] Entity reproducing: " << m_traits.species_name << std::endl;
	}
}

void Entity::plantBehavior(float dtime, const EnvironmentalFactors &env)
{
	// Update growth stage
	if (!m_state.mature) {
		float growth_factor = 1.0f;
		
		// Growth depends on sunlight and water
		float sunlight_factor = env.sunlight_intensity / 100.0f;
		float water_factor = m_state.resources[ResourceType::WATER] / 100.0f;
		
		growth_factor = sunlight_factor * water_factor;
		
		m_state.growth_stage += m_traits.growth_rate * growth_factor * dtime;
		
		// Check if plant is mature
		if (m_state.growth_stage >= 1.0f) {
			m_state.growth_stage = 1.0f;
			m_state.mature = true;
		}
	}
	
	// Consume water
	m_state.resources[ResourceType::WATER] -= m_traits.water_requirement * dtime;
	m_state.resources[ResourceType::WATER] = std::max(0.0f, m_state.resources[ResourceType::WATER]);
}

void Entity::animalBehavior(float dtime, const EnvironmentalFactors &env, const std::vector<std::shared_ptr<Entity>> &nearby_entities)
{
	// Update hunger and thirst
	m_state.hunger += 0.1f * dtime;
	m_state.thirst += 0.05f * dtime;
	
	// Update fatigue
	m_state.fatigue += 0.02f * dtime;
	
	// Clamp values
	m_state.hunger = std::min(m_state.hunger, 100.0f);
	m_state.thirst = std::min(m_state.thirst, 100.0f);
	m_state.fatigue = std::min(m_state.fatigue, 100.0f);
	
	// Seek food and water if needed
	if (m_state.hunger > 50.0f) {
		// TODO: Implement food seeking behavior
	} else if (m_state.thirst > 30.0f) {
		// TODO: Implement water seeking behavior
	} else if (m_state.fatigue > 70.0f) {
		// TODO: Implement resting behavior
	} else {
		// TODO: Implement random movement behavior
	}
	
	// Interact with nearby entities
	for (const auto &other : nearby_entities) {
		if (other == shared_from_this()) continue;
		
		float distance = (m_state.position - other->getPosition()).getLength();
		if (distance < m_traits.vision_range) {
			interact(other, distance);
		}
	}
}

void Entity::monsterBehavior(float dtime, const EnvironmentalFactors &env, const std::vector<std::shared_ptr<Entity>> &nearby_entities)
{
	// Similar to animal behavior but more aggressive
	m_state.hunger += 0.2f * dtime;
	m_state.thirst += 0.1f * dtime;
	m_state.fatigue += 0.03f * dtime;
	
	// Clamp values
	m_state.hunger = std::min(m_state.hunger, 100.0f);
	m_state.thirst = std::min(m_state.thirst, 100.0f);
	m_state.fatigue = std::min(m_state.fatigue, 100.0f);
	
	// Seek prey if hungry
	if (m_state.hunger > 30.0f) {
		// TODO: Implement prey seeking behavior
	} else if (m_state.thirst > 40.0f) {
		// TODO: Implement water seeking behavior
	} else {
		// TODO: Implement patrol behavior
	}
	
	// Interact with nearby entities
	for (const auto &other : nearby_entities) {
		if (other == shared_from_this()) continue;
		
		float distance = (m_state.position - other->getPosition()).getLength();
		if (distance < m_traits.vision_range) {
			interact(other, distance);
		}
	}
}

void Entity::resourceBehavior(float dtime, const EnvironmentalFactors &env)
{
	// Regenerate resource
	if (m_state.amount < m_traits.max_amount) {
		m_state.amount += m_traits.regeneration_rate * dtime;
		m_state.amount = std::min(m_state.amount, m_traits.max_amount);
	}
	
	// Update resource in state
	m_state.resources[ResourceType::WATER] = m_state.amount;
}

EcosystemSimulator::EcosystemSimulator(Server *server, Map *map)
	: m_server(server), m_map(map), m_current_time(0.0f), m_tick_accumulator(0.0f)
{
	// Initialize random number generator
	std::random_device rd;
	m_rng = std::mt19937(rd());
	
	// Initialize default species
	initDefaultSpecies();
	
	// Initialize interaction rules
	initInteractionRules();
}

void EcosystemSimulator::initialize()
{
	// Create initial entities
	createInitialEntities();
	
	infostream << "[Ecosystem] Simulator initialized" << std::endl;
}

void EcosystemSimulator::update(float dtime)
{
	m_tick_accumulator += dtime;
	
	// Update at fixed tick rate
	while (m_tick_accumulator >= DEFAULT_TICK_RATE) {
		m_tick_accumulator -= DEFAULT_TICK_RATE;
		
		// Update current time
		m_current_time += DEFAULT_TICK_RATE;
		
		// Update environmental factors
		updateEnvironmentalFactors(DEFAULT_TICK_RATE);
		
		// Get all entities
		auto entities = getEntities();
		
		// Update each entity
		for (auto &entity : entities) {
			if (!entity->isAlive()) continue;
			
			// Get nearby entities
			auto nearby_entities = getEntitiesInRadius(entity->getPosition(), 20.0f);
			
			// Get environmental factors at entity position
			EnvironmentalFactors env = getEnvironmentalFactors(entity->getPosition());
			
			// Update entity
			entity->update(DEFAULT_TICK_RATE, env, nearby_entities);
		}
		
		// Update entity interactions
		updateEntityInteractions();
		
		// Cleanup dead entities
		cleanupDeadEntities();
	}
}

void EcosystemSimulator::addEntity(const std::shared_ptr<Entity> &entity)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_entities.push_back(entity);
}

void EcosystemSimulator::removeEntity(const std::shared_ptr<Entity> &entity)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_entities.erase(std::remove(m_entities.begin(), m_entities.end(), entity), m_entities.end());
}

std::vector<std::shared_ptr<Entity>> EcosystemSimulator::getEntitiesInRadius(const v3f &pos, float radius) const
{
	std::vector<std::shared_ptr<Entity>> result;
	float radius_sq = radius * radius;
	
	std::lock_guard<std::mutex> lock(m_mutex);
	for (const auto &entity : m_entities) {
		if (!entity->isAlive()) continue;
		
		float distance_sq = (entity->getPosition() - pos).getLengthSQ();
		if (distance_sq <= radius_sq) {
			result.push_back(entity);
		}
	}
	
	return result;
}

EnvironmentalFactors EcosystemSimulator::getEnvironmentalFactors(const v3f &pos) const
{
	EnvironmentalFactors env;
	
	// Calculate sunlight intensity based on time of day
	float time_of_day = fmod(m_current_time / 100.0f, 24.0f); // 24 hours cycle
	float sunlight_angle = (time_of_day - 6.0f) / 12.0f * M_PI;
	
	if (time_of_day >= 6.0f && time_of_day <= 18.0f) {
		// Day time
		env.sunlight_intensity = 100.0f * sin(sunlight_angle);
	} else {
		// Night time
		env.sunlight_intensity = 10.0f;
	}
	
	// Calculate temperature based on height and sunlight
	float height_factor = (pos.Y / 100.0f) * 0.5f; // Cooler at higher altitudes
	float temperature_base = 25.0f - height_factor * 10.0f;
	float temperature_variation = 10.0f * sin(sunlight_angle);
		env.temperature = temperature_base + temperature_variation;
	
	// Calculate humidity (simplified)
	env.humidity = 50.0f + 20.0f * sin(fmod(m_current_time / 50.0f, 24.0f) / 24.0f * M_PI * 2);
	
	// Calculate nutrient level (simplified)
	env.nutrient_level = 70.0f;
	
	// Calculate pollution level (simplified)
	env.pollution_level = 10.0f;
	
	return env;
}

void EcosystemSimulator::addInteractionRule(const InteractionRule &rule)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_interaction_rules.push_back(rule);
}

void EcosystemSimulator::removeInteractionRulesForSpecies(const std::string &species_name)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_interaction_rules.erase(
		std::remove_if(m_interaction_rules.begin(), m_interaction_rules.end(),
			[&](const InteractionRule &rule) {
				return rule.species1 == species_name || rule.species2 == species_name;
			}),
		m_interaction_rules.end()
	);
}

const EntityTraits *EcosystemSimulator::getEntityTraits(const std::string &species_name) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto it = m_entity_traits.find(species_name);
	if (it != m_entity_traits.end()) {
		return &it->second;
	}
	
	return nullptr;
}

void EcosystemSimulator::addEntityTraits(const EntityTraits &traits)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_entity_traits[traits.species_name] = traits;
}

void EcosystemSimulator::updateEntityTraits(const EntityTraits &traits)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto it = m_entity_traits.find(traits.species_name);
	if (it != m_entity_traits.end()) {
		it->second = traits;
	}
}

void EcosystemSimulator::updateEnvironmentalFactors(float dtime)
{
	// TODO: Implement more sophisticated environmental updates
	// This could include weather patterns, season changes, etc.
}

void EcosystemSimulator::updateEntityInteractions()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Simple O(n^2) interaction check - optimize later
	for (size_t i = 0; i < m_entities.size(); ++i) {
		auto &entity1 = m_entities[i];
		if (!entity1->isAlive()) continue;
		
		for (size_t j = i + 1; j < m_entities.size(); ++j) {
			auto &entity2 = m_entities[j];
			if (!entity2->isAlive()) continue;
			
			float distance = (entity1->getPosition() - entity2->getPosition()).getLength();
			
			// Check interaction rules
			for (const auto &rule : m_interaction_rules) {
				if ((rule.species1 == entity1->getSpeciesName() && rule.species2 == entity2->getSpeciesName()) ||
					(rule.species1 == entity2->getSpeciesName() && rule.species2 == entity1->getSpeciesName())) {
					
					if (distance < rule.range) {
						// Apply interaction
						switch (rule.type) {
						case InteractionType::PREDATION:
							// Predator-prey interaction
							if (entity1->getType() == EntityType::MONSTER && entity2->getType() == EntityType::ANIMAL) {
								entity2->m_state.health -= rule.strength * dtime;
								entity1->m_state.energy += rule.strength * 0.5f * dtime;
							} else if (entity2->getType() == EntityType::MONSTER && entity1->getType() == EntityType::ANIMAL) {
								entity1->m_state.health -= rule.strength * dtime;
								entity2->m_state.energy += rule.strength * 0.5f * dtime;
							}
							break;
						case InteractionType::COMPETITION:
							// Competition for resources
							entity1->m_state.energy -= rule.strength * 0.5f * dtime;
							entity2->m_state.energy -= rule.strength * 0.5f * dtime;
							break;
						case InteractionType::SYMBIOSIS:
							// Symbiotic relationship
							entity1->m_state.energy += rule.strength * 0.5f * dtime;
							entity2->m_state.energy += rule.strength * 0.5f * dtime;
							break;
						default:
							break;
						}
					}
				}
			}
		}
	}
}

void EcosystemSimulator::handleEntityReproduction(const std::shared_ptr<Entity> &parent)
{
	// TODO: Implement actual entity reproduction
	// This should create a new entity near the parent
}

void EcosystemSimulator::cleanupDeadEntities()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	m_entities.erase(
		std::remove_if(m_entities.begin(), m_entities.end(),
			[](const std::shared_ptr<Entity> &entity) {
				return !entity->isAlive();
			}),
		m_entities.end()
	);
}

float EcosystemSimulator::getSunlightIntensity(const v3f &pos) const
{
	// TODO: Implement actual sunlight calculation based on map geometry
	return 80.0f;
}

float EcosystemSimulator::getTemperature(const v3f &pos) const
{
	// TODO: Implement actual temperature calculation
	return 20.0f;
}

float EcosystemSimulator::getHumidity(const v3f &pos) const
{
	// TODO: Implement actual humidity calculation
	return 50.0f;
}

float EcosystemSimulator::getNutrientLevel(const v3f &pos) const
{
	// TODO: Implement actual nutrient level calculation
	return 70.0f;
}

void EcosystemSimulator::initDefaultSpecies()
{
	// Plant species
	EntityTraits tree_traits;
	tree_traits.species_name = "tree";
	tree_traits.type = EntityType::PLANT;
	tree_traits.max_health = 100.0f;
	tree_traits.max_energy = 50.0f;
	tree_traits.metabolism_rate = 0.1f;
	tree_traits.reproduction_rate = 0.01f;
	tree_traits.lifespan = 1000.0f;
	tree_traits.growth_rate = 0.5f;
	tree_traits.water_requirement = 0.2f;
	tree_traits.sunlight_requirement = 0.8f;
	addEntityTraits(tree_traits);
	
	// Animal species
	EntityTraits rabbit_traits;
	rabbit_traits.species_name = "rabbit";
	rabbit_traits.type = EntityType::ANIMAL;
	rabbit_traits.max_health = 50.0f;
	rabbit_traits.max_energy = 30.0f;
	rabbit_traits.metabolism_rate = 0.5f;
	rabbit_traits.reproduction_rate = 0.1f;
	rabbit_traits.lifespan = 200.0f;
	rabbit_traits.movement_speed = 2.0f;
	rabbit_traits.vision_range = 10.0f;
	rabbit_traits.attack_strength = 1.0f;
	rabbit_traits.defense_strength = 1.0f;
	addEntityTraits(rabbit_traits);
	
	// Monster species
	EntityTraits wolf_traits;
	wolf_traits.species_name = "wolf";
	wolf_traits.type = EntityType::MONSTER;
	wolf_traits.max_health = 80.0f;
	wolf_traits.max_energy = 40.0f;
	wolf_traits.metabolism_rate = 0.8f;
	wolf_traits.reproduction_rate = 0.05f;
	wolf_traits.lifespan = 300.0f;
	wolf_traits.movement_speed = 3.0f;
	wolf_traits.vision_range = 15.0f;
	wolf_traits.attack_strength = 5.0f;
	wolf_traits.defense_strength = 3.0f;
	addEntityTraits(wolf_traits);
	
	// Resource species
	EntityTraits water_traits;
	water_traits.species_name = "water";
	water_traits.type = EntityType::RESOURCE;
	water_traits.max_health = 1000.0f;
	water_traits.max_energy = 0.0f;
	water_traits.metabolism_rate = 0.0f;
	water_traits.reproduction_rate = 0.0f;
	water_traits.lifespan = 0.0f;
	water_traits.max_amount = 1000.0f;
	water_traits.regeneration_rate = 0.5f;
	addEntityTraits(water_traits);
}

void EcosystemSimulator::initInteractionRules()
{
	// Predation: Wolf eats rabbit
	InteractionRule wolf_rabbit_predation;
	wolf_rabbit_predation.species1 = "wolf";
	wolf_rabbit_predation.species2 = "rabbit";
	wolf_rabbit_predation.type = InteractionType::PREDATION;
	wolf_rabbit_predation.strength = 5.0f;
	wolf_rabbit_predation.range = 8.0f;
	addInteractionRule(wolf_rabbit_predation);
	
	// Competition: Rabbits compete with each other
	InteractionRule rabbit_competition;
	rabbit_competition.species1 = "rabbit";
	rabbit_competition.species2 = "rabbit";
	rabbit_competition.type = InteractionType::COMPETITION;
	rabbit_competition.strength = 1.0f;
	rabbit_competition.range = 5.0f;
	addInteractionRule(rabbit_competition);
	
	// Symbiosis: Tree and water
	InteractionRule tree_water_symbiosis;
	tree_water_symbiosis.species1 = "tree";
	tree_water_symbiosis.species2 = "water";
	tree_water_symbiosis.type = InteractionType::SYMBIOSIS;
	tree_water_symbiosis.strength = 2.0f;
	tree_water_symbiosis.range = 3.0f;
	addInteractionRule(tree_water_symbiosis);
}

void EcosystemSimulator::createInitialEntities()
{
	// Create some trees
	for (int i = 0; i < 50; ++i) {
		v3f pos(
			randomFloat(-50.0f, 50.0f),
			0.0f,
			randomFloat(-50.0f, 50.0f)
		);
		
		auto tree = std::make_shared<Entity>("tree", pos);
		addEntity(tree);
	}
	
	// Create some rabbits
	for (int i = 0; i < 20; ++i) {
		v3f pos(
			randomFloat(-50.0f, 50.0f),
			0.5f,
			randomFloat(-50.0f, 50.0f)
		);
		
		auto rabbit = std::make_shared<Entity>("rabbit", pos);
		addEntity(rabbit);
	}
	
	// Create some wolves
	for (int i = 0; i < 5; ++i) {
		v3f pos(
			randomFloat(-50.0f, 50.0f),
			0.5f,
			randomFloat(-50.0f, 50.0f)
		);
		
		auto wolf = std::make_shared<Entity>("wolf", pos);
		addEntity(wolf);
	}
	
	// Create some water sources
	for (int i = 0; i < 10; ++i) {
		v3f pos(
			randomFloat(-50.0f, 50.0f),
			0.0f,
			randomFloat(-50.0f, 50.0f)
		);
		
		auto water = std::make_shared<Entity>("water", pos);
		addEntity(water);
	}
}

float EcosystemSimulator::randomFloat(float min, float max)
{
	std::uniform_real_distribution<float> dis(min, max);
	return dis(m_rng);
}

} // namespace Ecosystem