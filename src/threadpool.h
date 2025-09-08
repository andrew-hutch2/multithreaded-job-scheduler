#pragma once

#include "job.h"

//TreadPool class to handle thread management logic
class ThreadPool {
private:
    JobQueue jobQueue;
    std::vector<std::thread> workers;
    std::mutex outputMutex;
    std::atomic<bool> isShutdown{false};
    
    // Add this for fluent interface
    Job currentJob;

    void workerThread(int workerId);

public:
    ThreadPool(int numThreads);

    ~ThreadPool();

    // Original methods
    void submit(const Job& job);
    void submit(int jobId, std::function<void()> func, Priority priority, const std::vector<int>& dependencies = {});

    // Fluent interface methods
    ThreadPool& submitJob(int id, std::function<void()> func);
    ThreadPool& withPriority(Priority p);
    ThreadPool& dependsOn(int jobId);
    ThreadPool& dependsOn(const std::vector<int>& jobIds);
    void execute();

    void shutDown();
    bool empty();
    
    // Cancellation methods
    bool cancelJob(int jobId);
    void cancelJobs(const std::vector<int>& jobIds);
    bool isJobCanceled(int jobId);
    JobStatus getJobStatus(int jobId);
};