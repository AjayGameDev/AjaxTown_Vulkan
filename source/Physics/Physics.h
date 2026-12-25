#pragma once
#include "Maths.h"



struct Particle
{
    Vector3_double current_position;
    Vector3_double previous_position;
    Vector3_double render_position;

    Vector3_double velocity;
    float inverse_mass = 1.0f;

    Particle(Vector3_double& position)
    {
        current_position  = position;
        previous_position = position;
        render_position   = position;
    }

    Particle(double x,double y,double z,double inverseMass = 1.0f)
    {
        Vector3_double p(x,y,z);

        current_position  = p;
        previous_position = p;
        render_position   = p;
        inverse_mass      = inverseMass;

    }

    void Integrate(double dt)
    {
        if (inverse_mass == 0) // objects with infinite mass or pinned objects don't move
            return;


        // Run physics step
        previous_position = current_position;
        velocity.y += dt * -9.81f;
        current_position =  current_position + (velocity * dt);
    }

    void SolveFloorContraint()
    {
        if (inverse_mass == 0) // objects with infinite mass or pinned objects don't move
            return;

        // Solve contraint
        if (current_position.y < 0)
        {
            current_position.y = 0;
        }
    }

    void DeriveVelocity(double dt)
    {
        if (inverse_mass == 0) // objects with infinite mass or pinned objects don't move
            return;

        // Derive velocity after solving contraint
        velocity = (current_position - previous_position) / dt;

        //double damping = .1;
        //velocity = velocity *  std::max(0.0,1.0-damping * dt);
    }



};



struct Constraint_Distance
{
    size_t indexA; // index of particle A in physics particles
    size_t indexB; // index of particle B

    double target_distance; // this should be the distance between particles
    double compliance = 0; // inverse of stiffness(1/k) range = [0,infinity) so use non-negative float [ 0 means infinite stiffness, .00001 for bones/rigidbody/steel, .01 for cloth/rope, .1-1.0 for spring/softbody

    double lambda = 0; // force memory

    Constraint_Distance(size_t indexA,size_t indexB,double compliance,double restLength) : indexA(indexA),indexB(indexB),compliance(compliance),target_distance(restLength)
    {

    }

    void Reset()
    {
        lambda = 0;
    }


    void Solve(std::vector<Particle>& particles,double dt)
    {
        Particle& PA = particles[indexA];
        Particle& PB = particles[indexB];

        float wSum = PA.inverse_mass + PB.inverse_mass;
        if (wSum == 0)  return; // Both are pinned, no need to solve constraint

        Vector3_double normal = PB.current_position - PA.current_position; // Vector from A -> B

        double current_distance = normal.Magnitude(); // current distance between A and B
        if (current_distance < 1e-6f)   return;

        normal.Normalize(); // normal direction from A -> B


        double error = target_distance - current_distance; // Negative when stratched and positive when contract

        double alphaT = compliance / (dt * dt);
        double delta_lambda = (error - alphaT * lambda) / (wSum + alphaT);

        lambda += delta_lambda;

        Vector3_double correction = normal * delta_lambda;

        PA.current_position = PA.current_position - correction * PA.inverse_mass;
        PB.current_position = PB.current_position + correction * PB.inverse_mass;


    }


};


struct Physics
{
    std::vector<Particle> particles;
    uint8_t substeps = 32;
    std::vector<Constraint_Distance> constraints_distance;

    double fixedDeltaTime = 1.0/60.0;
    double accumulator   = 0;
    const double damping = 10.0;   // higher = calmer

    void Update(double deltaTime)
    {
        if (deltaTime > .1f)
            deltaTime = .1f;  // don't feed giant delta time if game is stuck or player is moving game around which causes large stutters or this is first frame

        accumulator += deltaTime;

        // physics loop runs at 16.6 ms but if we render a bit faster for lets say 16.5 ms then normally it would skip the physics step as accumulator < fixedDelta time
        // so that will skip physics step for this frame and accumulate 33.34 next frame so physics will run twice next frame
        // we can avoid this by checking if margin is small then run physics step anyway
        //if (std::abs(accumulator - fixedDeltaTime) < .0005f)
        //    accumulator  = fixedDeltaTime;


        // to keep system stable we feed it constant delta time, it reality hardware doesn't run at fixed 16.6 ms every frame but we can emulate that using accumulator
        // this will also make sure that game running on 120 fps and 60fps will get same physics behaviour
        while (accumulator >= fixedDeltaTime)
        {
            UpdatePhysics(fixedDeltaTime);
            accumulator -= fixedDeltaTime;
        }



    }


    void UpdatePhysics(double deltaTime)
    {
        double dt = deltaTime / static_cast<double>(substeps);



        for (auto& particle: particles)
        {
            particle.render_position = particle.current_position;
        }

        for (int i = 0; i < substeps; ++i)
        {
            for (auto& constraint: constraints_distance)      // Reset lambda at the start of each iteration
                constraint.Reset();

            for (auto& particle: particles)       // Run normal physics simulation step
                particle.Integrate(dt);


            for (auto& constraint: constraints_distance)      // Apply distance constraints
                constraint.Solve(particles,dt);

            //for (auto& particle: particles)      // Apply floor constraints
            //    particle.SolveFloorContraint();


            for (auto& particle: particles)    // Derive velocity after solving contraint
                particle.DeriveVelocity(dt);

        }

        HandleWobble(deltaTime); // sometimes particle just vibrate or jitter so make sure connected particles stay calm by damping based on their relative velocity


    }

    void HandleWobble(double dt)
    {

        double f = std::min(1.0, damping * dt);

        for (auto& c : constraints_distance)
        {
            Particle& a = particles[c.indexA];
            Particle& b = particles[c.indexB];
            double wa = a.inverse_mass, wb = b.inverse_mass;
            if (wa + wb == 0) continue;

            Vector3_double dv = b.velocity - a.velocity;
            a.velocity = a.velocity + dv * (f * wa / (wa + wb));
            b.velocity = b.velocity - dv * (f * wb / (wa + wb));
        }
    }

    void AddDistanceContraint(size_t index_A,size_t index_B,double compliance = 0,double restLength = 0)
    {
        if (restLength == 0)
        {
            Vector3_double direction = particles[index_B].current_position - particles[index_A].current_position;
            restLength = direction.Magnitude();
        }
        constraints_distance.emplace_back(index_A,index_B,compliance,restLength);
    }


    Vector3 GetPosition(size_t index)
    {
        // Physics step will run at 1/60 = 16.6 ms but if game is rendering at 120 or 140 fps then it will look like it's stuttering so we can smooth motion by
        // Lerping current position and previous render position
        double alpha = accumulator / fixedDeltaTime;
        Particle& P = particles[index];

        Vector3_double finalPosition = P.render_position * (1-alpha) + P.current_position *  alpha; // Linear interpolation Lerp(currentPosition,renerPosition,alpha);
        return finalPosition.ToVector3();

    }

};

