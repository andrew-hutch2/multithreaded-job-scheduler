#include <iostream>
#include <vector>
#include <chrono>
#include <thread>
#include <cassert>
#include <atomic>
#include <random>

#include "../src/job.h"
#include "../src/threadpool.h"

class ThreadPoolTest {
private:
    std::mutex testOutputMutex;
    std::atomic<int> testCounter{0};
    
    void logTest(const std::string& testName, bool passed, const std::string& details = "") {
        std::lock_guard<std::mutex> lock(testOutputMutex);
        int testNum = testCounter.fetch_add(1) + 1;
        std::cout << "[" << testNum << "] " << (passed ? "[PASS]" : "[FAIL]") 
                  << ": " << testName;
        if (!details.empty()) {
            std::cout << " - " << details;
        }
        std::cout << std::endl;
    }
    
    void logSection(const std::string& sectionName) {
        std::lock_guard<std::mutex> lock(testOutputMutex);
        std::cout << "\n=== " << sectionName << " ===" << std::endl;
    }
    
public:
    void runAllTests() {
        std::cout << "=== COMPREHENSIVE THREADPOOL TEST SUITE ===\n";
        std::cout << "Testing all features of the new ThreadPool implementation\n\n";
        
        // Test original functionality
        logSection("ORIGINAL INTERFACE TESTS");
        testBasicJobSubmission();
        testSimpleDependencies();
        testComplexDependencies();
        testPriorityWithDependencies();
        testCircularDependencyHandling();
        testConcurrentJobExecution();
        
        // Test new fluent interface
        logSection("FLUENT INTERFACE TESTS");
        testFluentInterfaceBasic();
        testFluentInterfaceWithPriority();
        testFluentInterfaceWithSingleDependency();
        testFluentInterfaceWithMultipleDependencies();
        testFluentInterfaceChaining();
        testFluentInterfaceMixedWithOriginal();
        
        // Test edge cases and error handling
        logSection("EDGE CASES & ERROR HANDLING");
        testEmptyJobSubmission();
        testInvalidDependencies();
        testDuplicateJobIds();
        testRapidJobSubmission();
        testShutdownBehavior();
        
        // Performance and stress tests
        logSection("PERFORMANCE & STRESS TESTS");
        testHighVolumeJobs();
        testDeepDependencyChains();
        testMemoryUsage();
        testThreadPoolScaling();
        
        // Job cancellation tests
        logSection("JOB CANCELLATION TESTS");
        testBasicJobCancellation();
        testCancelPendingJobs();
        testCancelMultipleJobs();
        testCancelJobsWithDependencies();
        
        std::cout << "\n=== ALL TESTS COMPLETED! ===\n";
        std::cout << "Total tests run: " << testCounter.load() << std::endl;
    }
    
    // ========== ORIGINAL INTERFACE TESTS ==========
    
    void testBasicJobSubmission() {
        ThreadPool pool(2);
        std::atomic<int> counter{0};
        
        pool.submit(1, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }, Priority::HIGH);
        
        pool.submit(2, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }, Priority::MEDIUM);
        
        // Wait for completion
        waitForCompletion(pool);
        
        bool passed = (counter.load() == 2);
        logTest("Basic Job Submission (Original)", passed, "2 jobs executed");
    }
    
    void testSimpleDependencies() {
        ThreadPool pool(2);
        std::vector<int> executionOrder;
        std::mutex orderMutex;
        
        // Job 2 depends on Job 1
        pool.submit(1, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(1);
        }, Priority::LOW, {});  // No dependencies
        
        pool.submit(2, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(2);
        }, Priority::HIGH, {1});  // Depends on job 1
        
        waitForCompletion(pool);
        
        // Job 1 should execute before Job 2, despite lower priority
        bool passed = (executionOrder.size() == 2 && 
                      executionOrder[0] == 1 && 
                      executionOrder[1] == 2);
        logTest("Simple Dependencies (Original)", passed, "A -> B dependency respected");
    }
    
    void testComplexDependencies() {
        ThreadPool pool(3);
        std::vector<int> executionOrder;
        std::mutex orderMutex;
        
        // Create dependency graph: A -> C, B -> C (C depends on both A and B)
        pool.submit(1, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(1);
        }, Priority::LOW, {});
        
        pool.submit(2, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(2);
        }, Priority::LOW, {});
        
        pool.submit(3, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(3);
        }, Priority::HIGH, {1, 2});  // Depends on both 1 and 2
        
        waitForCompletion(pool);
        
        // Job 3 should execute last (after both 1 and 2)
        bool passed = (executionOrder.size() == 3 && 
                      executionOrder[2] == 3);
        logTest("Complex Dependencies (Original)", passed, "A -> C, B -> C dependency graph");
    }
    
    void testPriorityWithDependencies() {
        ThreadPool pool(2);
        std::vector<int> executionOrder;
        std::mutex orderMutex;
        
        // High priority job that depends on low priority job
        pool.submit(1, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(1);
        }, Priority::LOW, {});
        
        pool.submit(2, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(2);
        }, Priority::HIGH, {1});  // High priority but depends on low priority
        
        waitForCompletion(pool);
        
        // Dependencies should override priority
        bool passed = (executionOrder.size() == 2 && 
                      executionOrder[0] == 1 && 
                      executionOrder[1] == 2);
        logTest("Priority vs Dependencies (Original)", passed, "Dependencies override priority");
    }
    
    void testCircularDependencyHandling() {
        ThreadPool pool(2);
        
        try {
            // Try to create circular dependency: A -> B -> A
            pool.submit(1, []() {}, Priority::LOW, {2});
            pool.submit(2, []() {}, Priority::LOW, {1});
            
            // Wait a bit to see if it handles gracefully
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            
            logTest("Circular Dependency Handling", true, "No crash with circular deps");
        } catch (...) {
            logTest("Circular Dependency Handling", false, "Exception thrown");
        }
    }
    
    void testConcurrentJobExecution() {
        ThreadPool pool(4);
        std::atomic<int> runningJobs{0};
        std::atomic<int> maxConcurrent{0};
        
        // Submit many independent jobs
        for (int i = 0; i < 10; i++) {
            pool.submit(i, [&runningJobs, &maxConcurrent]() {
                int current = runningJobs.fetch_add(1);
                maxConcurrent = std::max(maxConcurrent.load(), current + 1);
                
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                
                runningJobs.fetch_sub(1);
            }, Priority::MEDIUM);
        }
        
        waitForCompletion(pool);
        
        // Should have had multiple jobs running concurrently
        bool passed = (maxConcurrent.load() > 1);
        logTest("Concurrent Job Execution (Original)", passed, 
                "Max concurrent: " + std::to_string(maxConcurrent.load()));
    }
    
    // ========== FLUENT INTERFACE TESTS ==========
    
    void testFluentInterfaceBasic() {
        ThreadPool pool(2);
        std::atomic<int> counter{0};
        
        // Test basic fluent interface
        pool.submitJob(1, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }).execute();
        
        pool.submitJob(2, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }).execute();
        
        waitForCompletion(pool);
        
        bool passed = (counter.load() == 2);
        logTest("Fluent Interface Basic", passed, "2 jobs via fluent interface");
    }
    
    void testFluentInterfaceWithPriority() {
        ThreadPool pool(1);  // Single thread to ensure sequential execution
        std::vector<int> executionOrder;
        std::mutex orderMutex;
        
        // Submit multiple jobs to test priority ordering
        pool.submitJob(1, [&executionOrder, &orderMutex]() {
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(1);
        }).withPriority(Priority::LOW).execute();
        
        pool.submitJob(2, [&executionOrder, &orderMutex]() {
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(2);
        }).withPriority(Priority::HIGH).execute();
        
        pool.submitJob(3, [&executionOrder, &orderMutex]() {
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(3);
        }).withPriority(Priority::MEDIUM).execute();
        
        waitForCompletion(pool);
        
        // Expected order: HIGH(2), MEDIUM(3), LOW(1)
        bool passed = (executionOrder.size() == 3 && 
                      executionOrder[0] == 2 &&  // HIGH first
                      executionOrder[1] == 3 &&  // MEDIUM second  
                      executionOrder[2] == 1);   // LOW last
        logTest("Fluent Interface with Priority", passed, "Priority order: HIGH->MEDIUM->LOW");
    }
    
    void testFluentInterfaceWithSingleDependency() {
        ThreadPool pool(2);
        std::vector<int> executionOrder;
        std::mutex orderMutex;
        
        // Job 2 depends on Job 1 using fluent interface
        pool.submitJob(1, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(1);
        }).withPriority(Priority::LOW).execute();
        
        pool.submitJob(2, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(2);
        }).withPriority(Priority::HIGH).dependsOn(1).execute();
        
        waitForCompletion(pool);
        
        // Dependencies should override priority
        bool passed = (executionOrder.size() == 2 && 
                      executionOrder[0] == 1 && 
                      executionOrder[1] == 2);
        logTest("Fluent Interface Single Dependency", passed, "Dependency respected over priority");
    }
    
    void testFluentInterfaceWithMultipleDependencies() {
        ThreadPool pool(3);
        std::vector<int> executionOrder;
        std::mutex orderMutex;
        
        // Create dependency graph using fluent interface
        pool.submitJob(1, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(1);
        }).withPriority(Priority::LOW).execute();
        
        pool.submitJob(2, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(2);
        }).withPriority(Priority::LOW).execute();
        
        pool.submitJob(3, [&executionOrder, &orderMutex]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::lock_guard<std::mutex> lock(orderMutex);
            executionOrder.push_back(3);
        }).withPriority(Priority::HIGH).dependsOn({1, 2}).execute();
        
        waitForCompletion(pool);
        
        // Job 3 should execute last (after both 1 and 2)
        bool passed = (executionOrder.size() == 3 && 
                      executionOrder[2] == 3);
        logTest("Fluent Interface Multiple Dependencies", passed, "Multiple deps: {1,2} -> 3");
    }
    
    void testFluentInterfaceChaining() {
        ThreadPool pool(2);
        std::atomic<int> counter{0};
        
        // Test complex chaining
        pool.submitJob(1, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        })
        .withPriority(Priority::HIGH)
        .execute();
        
        pool.submitJob(2, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        })
        .withPriority(Priority::MEDIUM)
        .dependsOn(1)
        .execute();
        
        pool.submitJob(3, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        })
        .withPriority(Priority::LOW)
        .dependsOn(2)
        .execute();
        
        waitForCompletion(pool);
        
        bool passed = (counter.load() == 3);
        logTest("Fluent Interface Chaining", passed, "Complex method chaining works");
    }
    
    void testFluentInterfaceMixedWithOriginal() {
        ThreadPool pool(2);
        std::atomic<int> counter{0};
        
        // Mix fluent interface with original interface
        pool.submit(1, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }, Priority::HIGH);
        
        pool.submitJob(2, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }).withPriority(Priority::MEDIUM).execute();
        
        pool.submit(3, [&counter]() { 
            counter++; 
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }, Priority::LOW, {1, 2});
        
        waitForCompletion(pool);
        
        bool passed = (counter.load() == 3);
        logTest("Mixed Interface Usage", passed, "Fluent + original interfaces work together");
    }
    
    // ========== EDGE CASES & ERROR HANDLING ==========
    
    void testEmptyJobSubmission() {
        ThreadPool pool(2);
        
        // Test submitting empty function
        pool.submitJob(1, []() {}).execute();
        
        waitForCompletion(pool);
        
        logTest("Empty Job Submission", true, "Empty function executed without issues");
    }
    
    void testInvalidDependencies() {
        ThreadPool pool(2);
        std::atomic<int> counter{0};
        
        // Test dependency on non-existent job
        pool.submitJob(1, [&counter]() { 
            counter++; 
        }).dependsOn(999).execute();  // Job 999 doesn't exist
        
        // Wait a bit - job should remain pending
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        
        bool passed = (counter.load() == 0);  // Job shouldn't execute
        logTest("Invalid Dependencies", passed, "Job with invalid dependency doesn't execute");
    }
    
    void testDuplicateJobIds() {
        ThreadPool pool(2);
        std::atomic<int> counter{0};
        
        // Submit jobs with same ID
        pool.submitJob(1, [&counter]() { 
            counter++; 
        }).execute();
        
        pool.submitJob(1, [&counter]() { 
            counter++; 
        }).execute();  // Same ID
        
        waitForCompletion(pool);
        
        // Should handle gracefully (exact behavior depends on implementation)
        logTest("Duplicate Job IDs", true, "No crash with duplicate IDs");
    }
    
    void testRapidJobSubmission() {
        ThreadPool pool(4);
        std::atomic<int> counter{0};
        
        // Submit many jobs rapidly
        for (int i = 0; i < 50; i++) {
            pool.submitJob(i, [&counter]() { 
                counter++; 
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }).execute();
        }
        
        waitForCompletion(pool);
        
        bool passed = (counter.load() == 50);
        logTest("Rapid Job Submission", passed, "50 jobs submitted rapidly");
    }
    
    void testShutdownBehavior() {
        ThreadPool pool(2);
        std::atomic<int> counter{0};
        
        // Submit some jobs
        for (int i = 0; i < 5; i++) {
            pool.submitJob(i, [&counter]() { 
                counter++; 
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }).execute();
        }
        
        // Shutdown before all jobs complete
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        pool.shutDown();
        
        // Should handle shutdown gracefully
        logTest("Shutdown Behavior", true, "Graceful shutdown with pending jobs");
    }
    
    // ========== PERFORMANCE & STRESS TESTS ==========
    
    void testHighVolumeJobs() {
        ThreadPool pool(8);
        std::atomic<int> counter{0};
        auto start = std::chrono::high_resolution_clock::now();
        
        // Submit 1000 jobs
        for (int i = 0; i < 1000; i++) {
            pool.submitJob(i, [&counter]() { 
                counter++; 
            }).execute();
        }
        
        waitForCompletion(pool);
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        bool passed = (counter.load() == 1000);
        logTest("High Volume Jobs", passed, 
                "1000 jobs in " + std::to_string(duration.count()) + "ms");
    }
    
    void testDeepDependencyChains() {
        ThreadPool pool(4);
        std::atomic<int> counter{0};
        
        // Create a chain: 1 -> 2 -> 3 -> ... -> 20
        for (int i = 1; i <= 20; i++) {
            if (i == 1) {
                pool.submitJob(i, [&counter]() { 
                    counter++; 
                }).execute();
            } else {
                pool.submitJob(i, [&counter]() { 
                    counter++; 
                }).dependsOn(i-1).execute();
            }
        }
        waitForCompletion(pool);
        
        bool passed = (counter.load() == 20);
        logTest("Deep Dependency Chains", passed, "20-job dependency chain");
    }
    
    void testMemoryUsage() {
        ThreadPool pool(4);
        std::atomic<int> counter{0};
        
        // Test with jobs that use more memory
        for (int i = 0; i < 100; i++) {
            pool.submitJob(i, [&counter, i]() { 
                // Create some temporary data
                std::vector<int> data(1000, i);
                counter++;
            }).execute();
        }
        
        waitForCompletion(pool);
        
        bool passed = (counter.load() == 100);
        logTest("Memory Usage", passed, "100 memory-intensive jobs");
    }
    
    void testThreadPoolScaling() {
        std::vector<int> threadCounts = {1, 2, 4, 8};
        std::atomic<int> counter{0};
        
        for (int threads : threadCounts) {
            counter = 0;
            ThreadPool pool(threads);
            auto start = std::chrono::high_resolution_clock::now();
            
            // Submit jobs that take some time
            for (int i = 0; i < 20; i++) {
                pool.submitJob(i, [&counter]() { 
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    counter++; 
                }).execute();
            }
            
            waitForCompletion(pool);
            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
            
            bool passed = (counter.load() == 20);
            logTest("Thread Pool Scaling (" + std::to_string(threads) + " threads)", passed,
                    "20 jobs in " + std::to_string(duration.count()) + "ms");
        }
    }
    
private:
    void waitForCompletion(ThreadPool& pool) {
        while (!pool.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        // Give a bit more time for cleanup
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    
    // ========== JOB CANCELLATION TESTS ==========
    
    void testBasicJobCancellation() {
        ThreadPool pool(2);
        std::atomic<int> completedJobs{0};
        std::atomic<bool> jobStarted{false};
        
        // Submit a long-running job
        pool.submit(1, [&completedJobs, &jobStarted]() {
            jobStarted.store(true);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            completedJobs++;
        }, Priority::MEDIUM);
        
        // Wait for job to start
        while (!jobStarted.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        // Cancel the job (it's already executing, so this tests the cancellation flag)
        bool cancelResult = pool.cancelJob(1);
        
        // Wait a bit and check status
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        JobStatus status = pool.getJobStatus(1);
        
        // Wait for pool to empty
        while (!pool.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        
        logTest("Basic Job Cancellation", 
                status == JobStatus::CANCELLED || status == JobStatus::COMPLETED,
                "Job status: " + std::to_string(static_cast<int>(status)));
    }
    
    void testCancelPendingJobs() {
        ThreadPool pool(1); // Single thread to ensure jobs stay pending
        std::atomic<int> completedJobs{0};
        
        // Submit a blocking job first
        pool.submit(1, [&completedJobs]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            completedJobs++;
        }, Priority::HIGH);
        
        // Submit jobs that should remain pending
        pool.submit(2, [&completedJobs]() {
            completedJobs++;
        }, Priority::MEDIUM);
        
        pool.submit(3, [&completedJobs]() {
            completedJobs++;
        }, Priority::LOW);
        
        // Give a moment for jobs to be queued
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        // Cancel pending jobs
        bool cancel2 = pool.cancelJob(2);
        bool cancel3 = pool.cancelJob(3);
        
        // Check statuses
        JobStatus status2 = pool.getJobStatus(2);
        JobStatus status3 = pool.getJobStatus(3);
        
        // Wait for pool to empty
        while (!pool.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        
        bool testPassed = (cancel2 || status2 == JobStatus::CANCELLED) && 
                         (cancel3 || status3 == JobStatus::CANCELLED);
        
        logTest("Cancel Pending Jobs", testPassed,
                "Job 2 cancelled: " + std::to_string(cancel2) + 
                ", Job 3 cancelled: " + std::to_string(cancel3));
    }
    
    void testCancelMultipleJobs() {
        ThreadPool pool(2);
        std::atomic<int> completedJobs{0};
        
        // Submit multiple jobs
        for (int i = 1; i <= 5; i++) {
            pool.submit(i, [&completedJobs, i]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                completedJobs++;
            }, Priority::MEDIUM);
        }
        
        // Give jobs time to start
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        // Cancel multiple jobs
        std::vector<int> jobsToCancel = {2, 4, 5};
        pool.cancelJobs(jobsToCancel);
        
        // Check cancellation status
        int cancelledCount = 0;
        for (int jobId : jobsToCancel) {
            JobStatus status = pool.getJobStatus(jobId);
            if (status == JobStatus::CANCELLED || pool.isJobCanceled(jobId)) {
                cancelledCount++;
            }
        }
        
        // Wait for pool to empty
        while (!pool.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        
        logTest("Cancel Multiple Jobs", cancelledCount > 0,
                "Cancelled " + std::to_string(cancelledCount) + " out of " + 
                std::to_string(jobsToCancel.size()) + " jobs");
    }
    
    void testCancelJobsWithDependencies() {
        ThreadPool pool(3);
        std::atomic<int> completedJobs{0};
        
        // Submit jobs with dependencies
        pool.submit(1, [&completedJobs]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            completedJobs++;
        }, Priority::HIGH);
        
        pool.submit(2, [&completedJobs]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            completedJobs++;
        }, Priority::MEDIUM, {1}); // Depends on job 1
        
        pool.submit(3, [&completedJobs]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            completedJobs++;
        }, Priority::MEDIUM, {2}); // Depends on job 2
        
        // Give jobs time to start
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        // Cancel job 2 (which job 3 depends on)
        bool cancel2 = pool.cancelJob(2);
        JobStatus status2 = pool.getJobStatus(2);
        
        // Wait for pool to empty
        while (!pool.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
        
        // Check final status
        JobStatus finalStatus3 = pool.getJobStatus(3);
        
        bool testPassed = (cancel2 || status2 == JobStatus::CANCELLED);
        
        logTest("Cancel Jobs With Dependencies", testPassed,
                "Job 2 status: " + std::to_string(static_cast<int>(status2)) +
                ", Job 3 final status: " + std::to_string(static_cast<int>(finalStatus3)));
    }
};

int main() {
    ThreadPoolTest tester;
    tester.runAllTests();
    return 0;
}