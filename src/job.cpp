#include "job.h"
#include <algorithm>

// Add a job to the pending jobs
void JobQueue::pushToPending(const Job& job) {
    {
        std::lock_guard<std::mutex> lock(pendingMutex);
        pendingJobs[job.id] = job;
    }
    pendingCondition.notify_one();
}

void JobQueue::pushToQueue(const Job& job) {
    //seperate into scopes to prevent deadlocks
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        jobs.push(job);
        queueCondition.notify_one();
    }
    {
        std::lock_guard<std::mutex> lock2(pendingMutex);
        pendingJobs.erase(job.id);
    }
}

void JobQueue::push(const Job& job) {
    if (job.dependencies.empty()) {
        pushToQueue(job);
    }else{
        // Check if any dependencies are already completed
        std::lock_guard<std::mutex> lock(completedMutex);
        bool allDepsCompleted = true;
        for (int depId : job.dependencies) {
            if (completedJobs.find(depId) == completedJobs.end()) {
                allDepsCompleted = false;
                break;
            }
        }
        
        if (allDepsCompleted) {
            // All dependencies are already completed, add directly to queue
            pushToQueue(job);
        } else {
            // Some dependencies are still pending, add to pending jobs
            pushToPending(job);
        }
    }
}

// Get a job from the queue (blocks if empty)
bool JobQueue::pop(Job& job) {
    std::unique_lock<std::mutex> lock(queueMutex);
    
    // Wait until there's a job or we should stop
    queueCondition.wait(lock, [this] { return !jobs.empty() || shouldStop; });
    
    if (shouldStop && jobs.empty()) {
        return false;
    }
    
    job = std::move(jobs.top());
    jobs.pop();

    //ensures no race condition when checking if the queue is empty
    jobsInExecution++;

    return true;
}

// Signal all threads to stop
void JobQueue::stop() {
    shouldStop = true;
    queueCondition.notify_all();
}

// Check if queue is empty (for debugging)
bool JobQueue::empty(){
    std::lock_guard<std::mutex> lock(queueMutex);
    std::lock_guard<std::mutex> lock2(pendingMutex);

    if (shouldStop.load()) {
        return true;
    }
    return jobs.empty() && pendingJobs.empty() && jobsInExecution.load() == 0;
}

//handles updating dependencies and adding to queue if all dependencies are satisfied
void JobQueue::jobCompleted(const Job& job) {
    //ensures no race condition when checking if the queue is empty
    jobsInExecution--;
    {
        std::lock_guard<std::mutex> lock(completedMutex);
        completedJobs[job.id] = job;
    }
    
    // Collect jobs that are ready to be moved to the queue
    std::vector<Job> readyJobs;
    {
        std::lock_guard<std::mutex> lock2(pendingMutex);
        for (auto& [id, pendingJob] : pendingJobs) {
            if (pendingJob.remainingDependencies > 0) {
                auto it = std::find(pendingJob.dependencies.begin(), pendingJob.dependencies.end(), job.id);
                if (it != pendingJob.dependencies.end()) {
                    pendingJob.remainingDependencies--;
                    pendingJob.dependencies.erase(it);

                    if (pendingJob.remainingDependencies == 0) {
                        pendingJob.status = JobStatus::READY;
                        readyJobs.push_back(pendingJob);
                    }
                }
            }
        }
        
        // Remove ready jobs from pending
        for (const auto& readyJob : readyJobs) {
            pendingJobs.erase(readyJob.id);
        }
    }
    
    // Now add ready jobs to the queue (outside of pendingMutex lock)
    for (const auto& readyJob : readyJobs) {
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            jobs.push(readyJob);
            queueCondition.notify_one();
        }
    }
}

// Helper method to remove job from priority queue (for cancellation)
bool JobQueue::removeFromQueue(int jobId) {
    std::lock_guard<std::mutex> lock(queueMutex);
    
    // Create a temporary vector to hold jobs while we search
    std::vector<Job> tempJobs;
    bool found = false;
    
    // Pop all jobs and check each one
    while (!jobs.empty()) {
        Job job = jobs.top();
        jobs.pop();
        
        if (job.id == jobId) {
            found = true;
            // Don't add this job back (it's cancelled)
        } else {
            tempJobs.push_back(job);
        }
    }
    
    // Push all non-cancelled jobs back
    for (const auto& job : tempJobs) {
        jobs.push(job);
    }
    
    return found;
}

// Helper method to recursively cancel all jobs that depend on the given job
void JobQueue::cancelDependentJobs(int jobId) {
    std::vector<int> jobsToCancel;
    
    // Find all pending jobs that depend on the cancelled job
    {
        std::lock_guard<std::mutex> lock(pendingMutex);
        for (auto& [id, job] : pendingJobs) {
            // Check if this job has the cancelled job as a dependency
            if (std::find(job.dependencies.begin(), job.dependencies.end(), jobId) != job.dependencies.end()) {
                jobsToCancel.push_back(id);
            }
        }
    }
    
    // Recursively cancel each dependent job
    for (int dependentJobId : jobsToCancel) {
        // Cancel the dependent job (this will also trigger cascading cancellation)
        cancelJob(dependentJobId);
    }
}

// Cancel a specific job
bool JobQueue::cancelJob(int jobId) {
    bool jobWasCancelled = false;
    
    // Check if job is in pending jobs
    {
        std::lock_guard<std::mutex> lock(pendingMutex);
        auto it = pendingJobs.find(jobId);
        if (it != pendingJobs.end()) {
            Job cancelledJob = it->second;
            cancelledJob.status = JobStatus::CANCELLED;
            pendingJobs.erase(it);
            
            // Add to completed jobs (cancelled jobs are treated as completed for dependency resolution)
            {
                std::lock_guard<std::mutex> completedLock(completedMutex);
                completedJobs[jobId] = cancelledJob;
            }
            jobWasCancelled = true;
        }
    }
    
    // Check if job is in ready queue
    if (!jobWasCancelled && removeFromQueue(jobId)) {
        // Create a cancelled job entry for completed jobs
        Job cancelledJob;
        cancelledJob.id = jobId;
        cancelledJob.status = JobStatus::CANCELLED;
        
        // Add to completed jobs (cancelled jobs are treated as completed for dependency resolution)
        {
            std::lock_guard<std::mutex> completedLock(completedMutex);
            completedJobs[jobId] = cancelledJob;
        }
        jobWasCancelled = true;
    }
    
    // If job wasn't found in pending or ready queue, it might be executing
    if (!jobWasCancelled) {
        // Job might be executing - we can't cancel it directly
        // The worker thread will check the job status and handle it
        // For now, we'll mark it as cancelled in completed jobs
        Job cancelledJob;
        cancelledJob.id = jobId;
        cancelledJob.status = JobStatus::CANCELLED;
        
        std::lock_guard<std::mutex> completedLock(completedMutex);
        completedJobs[jobId] = cancelledJob;
        jobWasCancelled = true;
    }
    
    // If we successfully cancelled the job, cancel all jobs that depend on it
    if (jobWasCancelled) {
        cancelDependentJobs(jobId);
    }
    
    return jobWasCancelled;
}

// Cancel multiple jobs
void JobQueue::cancelJobs(const std::vector<int>& jobIds) {
    for (int jobId : jobIds) {
        cancelJob(jobId);
    }
}

// Check if a job is cancelled
bool JobQueue::isJobCanceled(int jobId) {
    // Check pending jobs first
    {
        std::lock_guard<std::mutex> lock(pendingMutex);
        auto it = pendingJobs.find(jobId);
        if (it != pendingJobs.end()) {
            return it->second.status == JobStatus::CANCELLED;
        }
    }
    
    // Check completed jobs
    {
        std::lock_guard<std::mutex> lock(completedMutex);
        auto it = completedJobs.find(jobId);
        if (it != completedJobs.end()) {
            return it->second.status == JobStatus::CANCELLED;
        }
    }
    
    return false; // Job not found or not cancelled
}

// Get job status
JobStatus JobQueue::getJobStatus(int jobId) {
    // Check pending jobs
    {
        std::lock_guard<std::mutex> lock(pendingMutex);
        auto it = pendingJobs.find(jobId);
        if (it != pendingJobs.end()) {
            return it->second.status;
        }
    }
    
    // Check completed jobs
    {
        std::lock_guard<std::mutex> lock(completedMutex);
        auto it = completedJobs.find(jobId);
        if (it != completedJobs.end()) {
            return it->second.status;
        }
    }
    
    // Job might be executing or in ready queue
    return JobStatus::EXECUTING; // Default assumption for jobs not found in other states
}
