#pragma once

#include <iostream>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <functional>
#include <atomic>
#include <chrono>
#include <unordered_set>
#include <unordered_map>

// Job struct with ID and function to execute
enum class Priority {LOW=0, MEDIUM=5, HIGH=10};
enum class JobStatus {PENDING, READY, EXECUTING, COMPLETED, CANCELLED};

struct Job {
    int id;
    std::function<void()> function;
    Priority priority;
    //ids of jobs that this job depends on
    std::vector<int> dependencies; 
    int remainingDependencies;
    //gives the status of the job
    JobStatus status;

    //default constructor
    Job() : id(0), function(nullptr), priority(Priority::LOW), remainingDependencies(0), status(JobStatus::PENDING) {}
    
    //constructor
    Job(int jobId, std::function<void()> func, Priority p = Priority::LOW, const std::vector<int>& deps = {}) 
        : id(jobId), function(std::move(func)), priority(p), dependencies(deps), remainingDependencies(deps.size()), 
          status(deps.empty() ? JobStatus::READY : JobStatus::PENDING) {}
    
    //copy constructor
    Job(const Job& other) 
        : id(other.id), function(other.function), priority(other.priority), 
          dependencies(other.dependencies), remainingDependencies(other.remainingDependencies),
          status(other.status) {}
    
    //move constructor
    Job(Job&& other) noexcept
        : id(other.id), function(std::move(other.function)), priority(other.priority),
          dependencies(std::move(other.dependencies)), remainingDependencies(other.remainingDependencies),
          status(other.status) {}
    
    //copy assignment operator
    Job& operator=(const Job& other) {
        if (this != &other) {
            id = other.id;
            function = other.function;
            priority = other.priority;
            dependencies = other.dependencies;
            remainingDependencies = other.remainingDependencies;
            status = other.status;
        }
        return *this;
    }
    
    //move assignment operator
    Job& operator=(Job&& other) noexcept {
        if (this != &other) {
            id = other.id;
            function = std::move(other.function);
            priority = other.priority;
            dependencies = std::move(other.dependencies);
            remainingDependencies = other.remainingDependencies;
            status = other.status;
        }
        return *this;
    }
};

//allows us to compare jobs in priority queue
struct JobCompare {
    bool operator() (const Job& a, const Job& b) {
        return a.priority < b.priority;
    }
};

// Thread-safe job queue
class JobQueue {
private:
    //stores jobs that are ready to be executed
    std::priority_queue<Job, std::vector<Job>, JobCompare> jobs;
    //mutex and condition for priority queue
    std::mutex queueMutex;
    std::condition_variable queueCondition;
    
    //stores jobs that are waiting for dependencies
    std::unordered_map<int, Job> pendingJobs;
    //mutex and condition for pending jobs
    std::mutex pendingMutex;
    std::condition_variable pendingCondition;

    //stores completed jobs (including cancelled jobs)
    std::unordered_map<int, Job> completedJobs;
    std::mutex completedMutex;
    std::condition_variable completedCondition;

    std::atomic<bool> shouldStop{false};
    //used to ensure no race condition when checking if the queue is empty
    std::atomic<int> jobsInExecution{0};

    // Add a job to the pending jobs
    void pushToPending(const Job& job);

    void pushToQueue(const Job& job);

    // Helper method to remove job from priority queue (for cancellation)
    bool removeFromQueue(int jobId);
    
    // Helper method to recursively cancel all jobs that depend on the given job
    void cancelDependentJobs(int jobId);
    
public:
    
    void push(const Job& job);
    
    // Get a job from the queue (blocks if empty)
    bool pop(Job& job);
    
    // Signal all threads to stop
    void stop();
    
    // Check if queue is empty (for debugging)
    bool empty();

    //handles updating dependencies and adding to queue if all dependencies are satisfied
    void jobCompleted(const Job& job);
    
    // Cancellation methods
    bool cancelJob(int jobId);
    void cancelJobs(const std::vector<int>& jobIds);
    bool isJobCanceled(int jobId);
    JobStatus getJobStatus(int jobId);
    
    
    // Helper method to check if job is ready (replaces isReady check)
    bool isJobReady(const Job& job) const {
        return job.status == JobStatus::READY;
    }
};